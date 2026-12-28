/* SPDX-License-Identifier: GPL-3.0-or-later
 * Bounded standard HPFS. The root Dnode contains sorted directory
 * entries. Each regular Fnode holds up to eight native allocation runs.
 * All disk addresses remain in 512-byte sectors even on 4K hosts.
 */
enum { MAP_DIR=20,BAD_LIST=24,UID_TABLE=28,DIR_MAP=36,MAP_BASE=40,
       DIR_BAND=32,FILES=32,RUNS=8,NAME_LIMIT=27,MAP_SIZE=2048,MAX_BANDS=256 };
typedef struct {unsigned at,n;} Run;
typedef struct {
    char name[NAME_LIMIT+1];
    unsigned len,size,count,stamp;
    Run run[RUNS];
} File;
typedef struct {
    unsigned total,bands,band,root,data,free,stamp;
    uint8_t map[MAX_BANDS*MAP_SIZE];
    File file[FILES];
} State;
static void p16(uint8_t *p,uint32_t x){p[0]=(uint8_t)x;p[1]=(uint8_t)(x>>8);}
static void p32(uint8_t *p,uint32_t x){p16(p,x);p16(p+2,x>>16);}
static int same(const void *a,const void *b,size_t n)
{const uint8_t *p=a,*q=b;while(n--)if(*p++!=*q++)return 0;return 1;}
static void *reserve(const Volume *v,size_t n){return v->host.allocate(v->host.context,n);}
static void release(const Volume *v,void *p){if(p)v->host.release(v->host.context,p);}
static unsigned clock_s(const Volume *v)
{return v->host.realtime_ns?(unsigned)(v->host.realtime_ns(v->host.context)/1000000000u):0;}
static int get_raw(const Volume *v,unsigned b,void *p,unsigned n)
{return rd(v,(uint64_t)b*SECTOR,p,n);}
static int put_raw(const Volume *v,unsigned b,const void *p,unsigned n)
{
    if(cancel(v))return IFS_FS_BUSY;
    uint8_t check[DNODE];if(n>sizeof(check))return IFS_FS_INVALID;
    int rc=ifs_fs_host_write_bytes_v2(&v->host,(uint64_t)b*SECTOR,p,n);
    if(!rc)rc=get_raw(v,b,check,n);
    return rc?rc:same(check,p,n)?IFS_FS_OK:IFS_FS_IO_ERROR;
}
static int barrier(const Volume *v)
{return v->host.flush(v->host.context)?IFS_FS_IO_ERROR:IFS_FS_OK;}
static void assign(uint8_t *p,unsigned b,int free)
{
    uint8_t mask=(uint8_t)(1u<<(b%8));
    if(free)p[b/8]|=mask;else p[b/8]&=(uint8_t)~mask;
}
static int geometry(const Volume *v,State *s)
{
    uint64_t bytes=v->host.volume_bytes;
    if(bytes<(16u<<20)||bytes>(UINT64_C(2)<<30)||bytes%4096||
       v->host.logical_sector_bytes>4096)return IFS_FS_UNSUPPORTED;
    s->total=(unsigned)(bytes/SECTOR);s->bands=(s->total+16383)/16384;
    s->band=MAP_BASE+4*s->bands;s->root=s->band+DIR_BAND;s->data=s->root+1+FILES;
    s->free=s->total-s->root-1;
    for(unsigned i=0;i<s->total/8;i++)s->map[i]=255;
    for(unsigned i=0;i<=s->root;i++)assign(s->map,i,0);
    return IFS_FS_OK;
}
static void make_super(const State *s,uint8_t *p)
{
    zero(p,SECTOR);p32(p,0xf995e849u);p32(p+4,0xfa53e9c5u);
    p[8]=2;p[9]=2;p32(p+12,s->root);p32(p+16,s->total);
    p32(p+24,MAP_DIR);p32(p+32,BAD_LIST);
    p32(p+48,DIR_BAND);p32(p+52,s->band);
    p32(p+56,s->band+DIR_BAND-1);p32(p+60,DIR_MAP);p32(p+96,UID_TABLE);
}
static void make_spare(uint8_t *p,int dirty)
{zero(p,SECTOR);p32(p,0xf9911849u);p32(p+4,0xfa5229c5u);p[8]=(uint8_t)dirty;}
static void map_directory(const State *s,uint8_t *p)
{
    zero(p,DNODE);
    for(unsigned i=0;i<s->bands;i++)p32(p+4*i,MAP_BASE+4*i);
}
static void make_fnode(const State *s,const File *f,uint8_t *p)
{
    zero(p,SECTOR);p32(p,0xf7e40aaeu);p32(p+28,s->root);p16(p+184,196);
    if(!f){
        p16(p+54,256);p[60]=7;p[61]=1;p16(p+62,20);
        p32(p+68,4);p32(p+72,s->band);return;
    }
    p[12]=(uint8_t)f->len;copy(p+13,f->name,f->len<15?f->len:15);
    p[60]=(uint8_t)(8-f->count);p[61]=(uint8_t)f->count;p16(p+62,8+12*f->count);
    unsigned offset=0;
    for(unsigned i=0;i<f->count;i++){
        uint8_t *r=p+64+i*12;
        p32(r,offset);p32(r+4,f->run[i].n);p32(r+8,f->run[i].at);offset+=f->run[i].n;
    }
    p32(p+160,f->size);
}
static int compare_names(const File *a,const File *b)
{
    for(unsigned i=0;i<a->len&&i<b->len;i++){
        int delta=(int)fold((uint8_t)a->name[i])-(int)fold((uint8_t)b->name[i]);
        if(delta)return delta;
    }
    return (int)a->len-(int)b->len;
}
static int legal(const char *p,unsigned n)
{
    if(!n||n>NAME_LIMIT||p[n-1]=='.'||p[n-1]==' ')return 0;
    for(unsigned i=0;i<n;i++){
        unsigned c=(uint8_t)p[i];
        if(c<32||c>=127||c=='/'||c==92||c==':'||c=='*'||c=='?'||
           c=='"'||c=='<'||c=='>'||c=='|')return 0;
    }
    return 1;
}
static unsigned dirent(uint8_t *p,unsigned id,unsigned flags,unsigned attr,
                       const char *name,unsigned len,unsigned bytes,unsigned stamp)
{
    unsigned n=(31+len+3)&~3u;p16(p,n);p[2]=(uint8_t)flags;p[3]=(uint8_t)attr;
    p32(p+4,id);p32(p+8,stamp);p32(p+12,bytes);p32(p+16,stamp);p32(p+20,stamp);
    p[30]=(uint8_t)len;copy(p+31,name,len);return n;
}
static unsigned attributes(const File *f)
{
    unsigned base=0,extension=0,dot=0;
    for(unsigned i=0;i<f->len;i++){
        unsigned c=(uint8_t)f->name[i];
        if(c=='.'){if(dot||!base)return 96;dot=1;}
        else if(c==' '||c=='+'||c==','||c==';'||c=='='||c=='['||c==']')return 96;
        else if(dot)extension++;else base++;
    }
    return base>8||extension>3?96:32;
}
static void make_directory(const State *s,uint8_t *p)
{
    unsigned order[FILES],count=0;
    for(unsigned i=0;i<FILES;i++)if(s->file[i].len){
        unsigned j=count++;
        while(j&&compare_names(s->file+i,s->file+order[j-1])<0){
            order[j]=order[j-1];j--;
        }
        order[j]=i;
    }
    zero(p,DNODE);p32(p,0x77e40aaeu);p[8]=1;p32(p+12,s->root);p32(p+16,s->band);
    unsigned at=20;at+=dirent(p+at,s->root,1,16,"\1\1",2,0,s->stamp);
    for(unsigned i=0;i<count;i++){
        const File *f=s->file+order[i];
        at+=dirent(p+at,s->root+1+order[i],0,attributes(f),f->name,f->len,f->size,f->stamp);
    }
    at+=dirent(p+at,0,8,0,"\377",1,0,0);p32(p+4,at);
}
static int lookup(const State *s,const char *path,unsigned *len)
{
    if(!path||path[0]!='/')return -2;
    unsigned n=0;while(n<=NAME_LIMIT&&path[n+1])n++;
    if(!legal(path+1,n))return -2;
    *len=n;
    for(unsigned i=0;i<FILES;i++)
        if(n==s->file[i].len&&equal_name(path+1,s->file[i].name,n))return (int)i;
    return -1;
}
