/* SPDX-License-Identifier: GPL-3.0-or-later */
static int load_file(const Volume *v,State *s,unsigned i,unsigned dirty,uint8_t *entry)
{
    uint8_t raw[SECTOR],want[SECTOR];File *f=s->file+i;
    int rc=get_raw(v,s->root+1+i,raw,SECTOR);if(rc)return rc;
    f->count=raw[61];f->size=le32(raw+160);
    if(f->count>RUNS||(!dirty&&f->size!=le32(entry+12)))return IFS_FS_CORRUPT;
    uint64_t bytes=0;
    for(unsigned j=0;j<f->count;j++){
        unsigned b=le32(raw+72+12*j),n=le32(raw+68+12*j);
        if(!n||b<s->data||b>=s->total||n>s->total-b)return IFS_FS_CORRUPT;
        for(unsigned k=0;k<n;k++){
            if(!bit(s->map,b+k))return IFS_FS_CORRUPT;
            assign(s->map,b+k,0);
        }
        s->free-=n;bytes+=(uint64_t)n*SECTOR;f->run[j]=(Run){b,n};
    }
    if(bytes<f->size||bytes-f->size>=SECTOR)return IFS_FS_CORRUPT;
    make_fnode(s,f,want);
    /* A rename publishes the Fnode hint before the directory. On a
     * dirty volume only the directory is authoritative for the name.
     * All other Fnode fields must still agree byte for byte. */
    if(dirty&&raw[12]&&raw[12]<=NAME_LIMIT)copy(raw+12,want+12,16);
    if(!same(raw,want,SECTOR))return IFS_FS_UNSUPPORTED;
    assign(s->map,s->root+1+i,0);s->free--;
    if(dirty)p32(entry+12,f->size);
    return IFS_FS_OK;
}
/* Recreate the exact allocation bitmap from the committed directory
 * and Fnodes. A dirty update may have extra allocations, never a free
 * bit for a block still referenced by a live file. */
static int inspect(const Volume *v,State *s,int *dirty)
{
    zero(s,sizeof(*s));int rc=geometry(v,s);if(rc)return rc;
    uint8_t raw[DNODE],want[DNODE];
    rc=get_raw(v,16,raw,SECTOR);if(rc)return rc;
    make_super(s,want);if(!same(raw,want,SECTOR))return IFS_FS_UNSUPPORTED;
    rc=get_raw(v,17,raw,SECTOR);if(rc)return rc;
    *dirty=raw[8]&1;make_spare(want,*dirty);
    if(!same(raw,want,SECTOR))return IFS_FS_UNSUPPORTED;
    rc=get_raw(v,MAP_DIR,raw,DNODE);if(rc)return rc;
    map_directory(s,want);if(!same(raw,want,DNODE))return IFS_FS_CORRUPT;
    rc=get_raw(v,DIR_MAP,raw,DNODE);if(rc)return rc;
    zero(want,DNODE);want[0]=254;if(!same(raw,want,DNODE))return IFS_FS_CORRUPT;
    rc=get_raw(v,s->root,raw,SECTOR);if(rc)return rc;
    make_fnode(s,NULL,want);if(!same(raw,want,SECTOR))return IFS_FS_UNSUPPORTED;
    rc=get_raw(v,s->band,raw,DNODE);if(rc)return rc;
    unsigned end=le32(raw+4);s->stamp=le32(raw+28);
    if(end>DNODE||end<88)return IFS_FS_CORRUPT;
    for(unsigned at=56;at<end-32;){
        if(end-at<64)return IFS_FS_CORRUPT;
        uint8_t *entry=raw+at;
        unsigned n=entry[30],size=le16(entry),b=le32(entry+4);
        if(size!=((31+n+3)&~3u)||size>end-at-32||b<=s->root||b>=s->data||
           !legal((const char *)entry+31,n))return IFS_FS_CORRUPT;
        unsigned i=b-s->root-1;File *f=s->file+i;
        if(f->len)return IFS_FS_CORRUPT;
        f->len=n;copy(f->name,entry+31,n);f->stamp=le32(entry+8);
        for(unsigned j=0;j<FILES;j++)if(j!=i&&s->file[j].len&&
            !compare_names(f,s->file+j))return IFS_FS_CORRUPT;
        rc=load_file(v,s,i,*dirty,entry);if(rc)return rc;
        at+=size;
    }
    make_directory(s,want);
    if(!same(raw,want,DNODE))return IFS_FS_CORRUPT;
    for(unsigned i=0;i<s->bands;i++){
        if(cancel(v))return IFS_FS_BUSY;
        rc=get_raw(v,MAP_BASE+i*4,raw,DNODE);if(rc)return rc;
        const uint8_t *expected=s->map+i*DNODE;
        for(unsigned j=0;j<DNODE;j++)
            if((raw[j]&~expected[j])||(!*dirty&&raw[j]!=expected[j]))return IFS_FS_CORRUPT;
    }
    return IFS_FS_OK;
}
static int check_impl(void *p,uint32_t flags,uint64_t *errors)
{
    if(flags||!errors)return IFS_FS_INVALID;
    *errors=0;Volume *v=mounted(p);if(!v)return IFS_FS_INVALID;
    State *s=reserve(v,sizeof(*s));if(!s)return IFS_FS_NO_MEMORY;
    int dirty=0,rc=inspect(v,s,&dirty);
    if(!rc&&dirty)rc=IFS_FS_CORRUPT;
    if(rc==IFS_FS_CORRUPT)*errors=1;
    release(v,s);return rc;
}
static int format_impl(const IfsFsHostRuntimeV2 *h,uint32_t variant,const char *label,uint32_t flags)
{
    if(!ifs_fs_host_v2_valid(h))return IFS_FS_INVALID;
    if(h->capabilities&IFS_FS_HOST_READ_ONLY)return IFS_FS_ACCESS;
    if(variant!=1||flags)return IFS_FS_UNSUPPORTED;
    for(unsigned i=0;i<SLOTS;i++)if(slots[i].token)return IFS_FS_BUSY;
    if(!label||!*label)label="NO NAME";
    unsigned n=0;
    while(label[n]){
        if(n>=11||label[n]<32||label[n]>126||label[n]=='/'||label[n]==92)return IFS_FS_INVALID;
        n++;
    }
    Volume v={0};
    copy(&v.host,h,h->structure_bytes<sizeof(*h)?h->structure_bytes:sizeof(*h));
    State *s=reserve(&v,sizeof(*s));if(!s)return IFS_FS_NO_MEMORY;
    zero(s,sizeof(*s));int rc=geometry(&v,s);if(rc)goto done;
    uint8_t page[DNODE],boot[SECTOR];zero(boot,sizeof(boot));
    boot[0]=0xeb;boot[1]=0x3c;boot[2]=0x90;copy(boot+3,"IBM  4.5",8);
    p16(boot+11,SECTOR);boot[13]=1;p16(boot+14,16);boot[21]=0xf8;
    p16(boot+24,63);p16(boot+26,255);p32(boot+32,s->total);
    boot[36]=128;boot[38]=0x28;rc=ifs_fs_host_random_bytes_v2(h,boot+39,4);if(rc)goto done;
    for(unsigned i=0;i<11;i++)boot[43+i]=i<n?(uint8_t)fold((uint8_t)label[i]):32;
    copy(boot+54,"HPFS    ",8);p16(boot+510,0xaa55);
    s->stamp=clock_s(&v);
    zero(page,DNODE);rc=put_raw(&v,16,page,DNODE);
    if(!rc)rc=barrier(&v);
    for(unsigned b=0;!rc&&b<MAP_BASE;b+=4)rc=put_raw(&v,b,page,DNODE);
    if(!rc)rc=put_raw(&v,0,boot,SECTOR);
    map_directory(s,page);if(!rc)rc=put_raw(&v,MAP_DIR,page,DNODE);
    zero(page,DNODE);page[0]=254;
    if(!rc)rc=put_raw(&v,DIR_MAP,page,DNODE);
    for(unsigned i=0;!rc&&i<s->bands;i++)rc=put_raw(&v,MAP_BASE+4*i,s->map+i*DNODE,DNODE);
    make_directory(s,page);if(!rc)rc=put_raw(&v,s->band,page,DNODE);
    make_fnode(s,NULL,page);if(!rc)rc=put_raw(&v,s->root,page,SECTOR);
    make_spare(page,0);if(!rc)rc=put_raw(&v,17,page,SECTOR);
    if(!rc)rc=barrier(&v);
    make_super(s,page);if(!rc)rc=put_raw(&v,16,page,SECTOR);
    if(!rc)rc=barrier(&v);
    if(!rc){
        int dirty=0;rc=inspect(&v,s,&dirty);
        if(!rc&&dirty)rc=IFS_FS_CORRUPT;
        if(!rc){Volume result={0};rc=discover(h,&result);if(!rc)dispose(&result);}
    }
done:
    release(&v,s);return rc;
}
static int profile(IfsFsFormatProfileV2 *p)
{
    if(!p||p->structure_bytes<sizeof(*p))return IFS_FS_INVALID;
    *p=(IfsFsFormatProfileV2){.structure_bytes=sizeof(*p),
        .flags=IFS_FS_FORMAT_ACCEPTS_LABEL|IFS_FS_FORMAT_REQUIRE_CHECK,
        .format_variant=1,.probe_variant=1,.exact_block_bytes=SECTOR,
        .layout=IFS_FS_LAYOUT_MULTI_EXTENT,.minimum_bytes=16u<<20,
        .recommended_bytes=128u<<20,.maximum_bytes=UINT64_C(2)<<30};
    return IFS_FS_OK;
}
static const IfsFsFormatProfileOpsV2 format_ops={
    .header={2,sizeof(format_ops),IFS_FS_GROUP_FORMAT_PROFILE,0,IFS_FS_FORMAT_PROFILE_DEFAULT},
    .get_default=profile};
