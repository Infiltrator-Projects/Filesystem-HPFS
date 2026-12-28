/* SPDX-License-Identifier: GPL-3.0-or-later
 * Use the native spare-block dirty bit, a verified replacement payload,
 * and ordered bitmap / Fnode / directory publication. The old ranges
 * remain allocated until the replacement Fnode is durable.
 */
static int writable(Volume *v)
{
    if(!v)return IFS_FS_INVALID;
    if(v->host.capabilities&IFS_FS_HOST_READ_ONLY)return IFS_FS_ACCESS;
    return v->dirty||v->plan?IFS_FS_BUSY:IFS_FS_OK;
}
static int offline_mount(const IfsFsHostRuntimeV2 *h,void **out,IfsFsVolumeInfoV2 *o)
{
    if(!out||!o||o->structure_bytes<sizeof(*o))return IFS_FS_INVALID;
    *out=NULL;if(!ifs_fs_host_v2_valid(h))return IFS_FS_INVALID;
    int writer=!(h->capabilities&IFS_FS_HOST_READ_ONLY);
    for(unsigned i=0;i<SLOTS;i++)if(slots[i].token&&
        (writer||!(slots[i].host.capabilities&IFS_FS_HOST_READ_ONLY)))return IFS_FS_BUSY;
    if(!writer)return mount_impl(h,out,o);
    if(generation==UINTPTR_MAX)return IFS_FS_BUSY;
    Volume v={0};copy(&v.host,h,h->structure_bytes<sizeof(*h)?h->structure_bytes:sizeof(*h));
    State *s=reserve(&v,sizeof(*s));if(!s)return IFS_FS_NO_MEMORY;
    v.state=s;
    int rc=inspect(&v,s,&v.dirty);
    if(rc){dispose(&v);return rc;}
    v.variant=1;v.root=s->root;v.sectors=s->total;v.bmdir=MAP_DIR;
    v.band_count=DIR_BAND;v.band_start=s->band;v.dmap=DIR_MAP;
    rc=bitmap_load(&v);if(rc){dispose(&v);return rc;}
    v.token=++generation;slots[0]=v;*out=(void *)v.token;
    info(&v,o);o->max_name_bytes=NAME_LIMIT;
    return IFS_FS_OK;
}
static State *clone_state(const Volume *v)
{
    State *s=reserve(v,sizeof(*s));if(s)copy(s,v->state,sizeof(*s));
    return s;
}
static int mark_spare(Volume *v,int dirty)
{
    uint8_t spare[SECTOR];make_spare(spare,dirty);
    int rc=put_raw(v,17,spare,SECTOR);
    return rc?rc:barrier(v);
}
static int publish_map(Volume *v,const State *s,int interim)
{
    uint8_t page[MAP_SIZE];
    for(unsigned j=0;j<s->bands;j++){
        uint8_t *current=v->bits+j*MAP_SIZE;
        const uint8_t *target=s->map+j*MAP_SIZE;
        if(same(current,target,MAP_SIZE))continue;
        if(interim){
            for(unsigned k=0;k<MAP_SIZE;k++)page[k]=current[k]&target[k];
            target=page;
        }
        int rc=put_raw(v,MAP_BASE+4*j,target,MAP_SIZE);if(rc)return rc;
        copy(current,target,MAP_SIZE);
    }
    return IFS_FS_OK;
}
static int finish(Volume *v,State *next)
{
    uint8_t root[DNODE];make_directory(next,root);
    int rc=put_raw(v,next->band,root,DNODE);
    if(!rc)rc=barrier(v);
    if(!rc)rc=publish_map(v,next,0);
    if(!rc)rc=barrier(v);
    if(!rc)rc=mark_spare(v,0);
    if(!rc){
        v->dirty=0;v->free_sectors=next->free;
        copy(v->state,next,sizeof(*next));
    }
    return rc;
}
static int submit(Volume *v,State *next,unsigned i)
{
    if(cancel(v))return IFS_FS_BUSY;
    v->dirty=1;
    int rc=mark_spare(v,1);
    if(!rc)rc=publish_map(v,next,1);
    if(!rc)rc=barrier(v);
    if(!rc&&next->file[i].len){
        uint8_t node[SECTOR];make_fnode(next,next->file+i,node);
        rc=put_raw(v,next->root+i+1,node,SECTOR);
    }
    if(!rc)rc=barrier(v);
    if(!rc)rc=finish(v,next);
    return rc;
}
static int recover_impl(void *handle,uint32_t flags,uint64_t *count)
{
    if(!count||flags)return IFS_FS_INVALID;
    *count=0;Volume *v=mounted(handle);if(!v)return IFS_FS_INVALID;
    if(v->host.capabilities&IFS_FS_HOST_READ_ONLY)return IFS_FS_ACCESS;
    if(v->plan)return IFS_FS_BUSY;
    State *s=reserve(v,sizeof(*s));if(!s)return IFS_FS_NO_MEMORY;
    int dirty=0,rc=inspect(v,s,&dirty);
    if(!rc&&dirty){
        /* Reload the media after any failed or short write. Never use
         * an earlier in-memory free-space count to choose repairs. */
        rc=get_raw(v,MAP_BASE,v->bits,s->bands*MAP_SIZE);
        for(unsigned i=0;!rc&&i<FILES;i++)if(s->file[i].len){
            uint8_t node[SECTOR],expect[SECTOR];
            make_fnode(s,s->file+i,expect);
            rc=get_raw(v,s->root+1+i,node,SECTOR);
            if(!rc&&!same(node+12,expect+12,16))rc=put_raw(v,s->root+1+i,expect,SECTOR);
        }
        if(!rc)rc=finish(v,s);
        if(!rc)rc=inspect(v,s,&dirty);
        if(!rc&&dirty)rc=IFS_FS_CORRUPT;
        if(!rc)*count=1;
    }
    if(!rc){
        copy(v->bits,s->map,s->bands*MAP_SIZE);
        copy(v->state,s,sizeof(*s));v->free_sectors=s->free;v->dirty=0;
    }else v->dirty=1;
    release(v,s);return rc;
}
static int sync_impl(void *handle)
{
    Volume *v=mounted(handle);if(!v)return IFS_FS_INVALID;
    if(v->host.capabilities&IFS_FS_HOST_READ_ONLY)return IFS_FS_ACCESS;
    return v->dirty?IFS_FS_BUSY:barrier(v);
}
static int change_entry(void *handle,const char *path,const char *to,unsigned type)
{
    Volume *v=mounted(handle);int rc=writable(v);if(rc)return rc;
    if(type!=IFS_FS_ENTRY_FILE)return IFS_FS_UNSUPPORTED;
    State *s=clone_state(v);if(!s)return IFS_FS_NO_MEMORY;
    unsigned n=0;
    int index=lookup(s,path,&n);
    if(index==-2)rc=IFS_FS_INVALID;
    else if(to&&index<0)rc=IFS_FS_NOT_FOUND;
    else if(!to&&index>=0)rc=IFS_FS_EXISTS;
    else if(!to){
        for(index=0;index<FILES&&s->file[index].len;index++){}
        if(index==FILES)rc=IFS_FS_NO_SPACE;
        else{assign(s->map,s->root+1+index,0);--s->free;}
    }else{
        int dest=lookup(s,to,&n);
        if(dest==-2)rc=IFS_FS_INVALID;
        else if(dest>=0&&dest!=index)rc=IFS_FS_EXISTS;
    }
    if(!rc){
        File *f=s->file+index;
        f->len=n;copy(f->name,(to?to:path)+1,n);f->name[n]=0;
        f->stamp=clock_s(v);rc=submit(v,s,(unsigned)index);
    }
    release(v,s);return rc;
}
static unsigned sectors(uint32_t bytes){return (unsigned)(((uint64_t)bytes+511)/512);}
static int append(File *f,unsigned at,unsigned n)
{
    if(!n)return IFS_FS_OK;
    if(f->count){
        Run *last=f->run+f->count-1;
        if(last->at+last->n==at){last->n+=n;return IFS_FS_OK;}
    }
    if(f->count==RUNS)return IFS_FS_NO_SPACE;
    f->run[f->count++]=(Run){at,n};return IFS_FS_OK;
}
static unsigned physical(const File *f,unsigned k)
{
    for(unsigned i=0;i<f->count;i++){
        if(k<f->run[i].n)return f->run[i].at+k;
        k-=f->run[i].n;
    }
    return 0;
}
static int subrange(const File *src,File *dst,unsigned start,unsigned end)
{
    unsigned j=0;
    for(unsigned i=0;i<src->count&&j<end;i++){
        Run r=src->run[i];unsigned z=j+r.n;
        if(start<z){
            unsigned lo=start>j?start:j,hi=end<z?end:z;
            int rc=append(dst,r.at+lo-j,hi-lo);if(rc)return rc;
        }
        j=z;
    }
    return IFS_FS_OK;
}
static unsigned choose(const State *s,unsigned n)
{
    unsigned run=0;
    for(unsigned b=s->data;b<s->total;b++){
        if(!bit(s->map,b))run=0;
        else if(++run==n)return b+1-run;
    }
    return 0;
}
static int replace(Volume *v,unsigned i,uint64_t at,const uint8_t *src,
                   unsigned n,unsigned dest,uint32_t size)
{
    const State *before=v->state;
    const File *old=before->file+i;
    unsigned prior=sectors(old->size),total=sectors(size);
    unsigned first=dest?0:(unsigned)((at>old->size?old->size:at)/512);
    unsigned end=dest?total:sectors((uint32_t)(at+n));
    if(size<old->size)first=end=total;
    if(end>total||first>end)return IFS_FS_INVALID;
    unsigned count=end-first,start=dest?dest:count?choose(before,count):0;
    if(count&&(!start||start>=before->total||count>before->total-start))return IFS_FS_NO_SPACE;
    State *s=clone_state(v);if(!s)return IFS_FS_NO_MEMORY;
    File *f=s->file+i;f->size=size;f->count=0;
    if(!dest)f->stamp=clock_s(v);
    int rc=subrange(old,f,0,first);
    if(!rc)rc=append(f,start,count);
    if(!rc&&total>end)rc=subrange(old,f,end,total);
    unsigned last=total<prior?prior:end;
    for(unsigned j=first;!rc&&j<prior&&j<last;j++){
        unsigned b=physical(old,j);if(!b){rc=IFS_FS_CORRUPT;break;}
        assign(s->map,b,1);s->free++;
    }
    uint8_t data[DNODE];
    for(unsigned j=0;!rc&&j<count;){
        unsigned batch=count-j>4?4:count-j;
        for(unsigned k=0;k<batch;k++){
            unsigned b=start+j+k,logical=first+j+k;
            if(!bit(before->map,b)){rc=IFS_FS_BUSY;break;}
            assign(s->map,b,0);s->free--;
            uint64_t lo=(uint64_t)logical*512,hi=lo+512;
            uint8_t *page=data+k*512;
            if(lo<old->size&&(lo<at||hi>at+n)){
                rc=get_raw(v,physical(old,logical),page,512);if(rc)break;
                if(hi>old->size)zero(page+(old->size-lo),(size_t)(hi-old->size));
            }else zero(page,512);
            if(n&&lo<at+n&&hi>at){
                uint64_t a=lo>at?lo:at,z=hi<at+n?hi:at+n;
                copy(page+(a-lo),src+(a-at),(size_t)(z-a));
            }
        }
        if(!rc)rc=put_raw(v,start+j,data,batch*512);
        j+=batch;
    }
    if(!rc)rc=submit(v,s,i);
    release(v,s);return rc;
}
static int change_data(void *handle,const char *path,uint64_t at,const void *src,unsigned n,int resize)
{
    Volume *v=mounted(handle);int rc=writable(v);if(rc)return rc;
    if(at>UINT32_MAX||n>UINT32_MAX-at||(!src&&n))return IFS_FS_INVALID;
    State *s=v->state;unsigned len;
    int i=lookup(s,path,&len);
    if(i<0)return i==-2?IFS_FS_INVALID:IFS_FS_NOT_FOUND;
    File *f=s->file+i;
    if((!resize&&!n)||(resize&&at==f->size))return IFS_FS_OK;
    uint32_t size=resize||at+n>f->size?(uint32_t)(at+n):f->size;
    if(sectors(size)>s->total-s->data)return IFS_FS_NO_SPACE;
    return replace(v,(unsigned)i,at,src,n,0,size);
}
static int remove_impl(void *handle,const char *path)
{
    Volume *v=mounted(handle);int rc=writable(v);if(rc)return rc;
    unsigned len;int i=lookup(v->state,path,&len);
    if(i<0)return i==-2?IFS_FS_INVALID:IFS_FS_NOT_FOUND;
    State *s=clone_state(v);if(!s)return IFS_FS_NO_MEMORY;
    File *f=s->file+i;
    for(unsigned j=0;j<f->count;j++){
        Run r=f->run[j];for(unsigned k=0;k<r.n;k++)assign(s->map,r.at+k,1);
        s->free+=r.n;
    }
    zero(f,sizeof(*f));assign(s->map,s->root+1+i,1);s->free++;
    rc=submit(v,s,(unsigned)i);release(v,s);return rc;
}
