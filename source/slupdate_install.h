#ifndef SLUPDATE_INSTALL_H
#define SLUPDATE_INSTALL_H
/* Fixed, local paths only. Call after the network worker and ROMFS close.
 * Never erase the only bootable copy. FAT rename is not power-loss atomic. */
#define SLU_TARGET "sdmc:/3ds/StereoLab/StereoLab.3dsx"
#define SLU_RECOVERY "sdmc:/3ds/StereoLab/data/recovery"
#define SLU_BACKUP SLU_RECOVERY "/rollback.bak"
#define SLU_PREVIOUS SLU_RECOVERY "/previous.bak"
#define SLU_REJECTED SLU_RECOVERY "/rejected.bak"
#define SLU_LEGACY_BACKUP "sdmc:/3ds/StereoLab-rollback.3dsx"
#define SLU_LEGACY_PREVIOUS "sdmc:/3ds/StereoLab-previous.3dsx"
#define SLU_LEGACY_REJECTED "sdmc:/3ds/StereoLab-rejected.3dsx"
#define SLU_PART "sdmc:/3ds/StereoLab-install.part"
#define SLU_CANDIDATE SLU_DIR "/candidate.3dsx"
#define SLU_MANIFEST SLU_DIR "/candidate.slu"
static bool slu_exists(const char *p){struct stat s;return stat(p,&s)==0;}
static bool slu_recoveryPrepare(void){
    mkdir("sdmc:/3ds/StereoLab/data",0777);mkdir(SLU_RECOVERY,0777);
    const char *old[]={SLU_LEGACY_BACKUP,SLU_LEGACY_PREVIOUS,SLU_LEGACY_REJECTED};
    const char *dest[]={SLU_BACKUP,SLU_PREVIOUS,SLU_REJECTED};
    for(int i=0;i<3;i++)if(slu_exists(old[i])){
        if(slu_exists(dest[i])||rename(old[i],dest[i]))return false;
    }
    struct stat st;return stat(SLU_RECOVERY,&st)==0&&S_ISDIR(st.st_mode);
}
static void (*slu_installProgress)(const char*,size_t,size_t);
static const char *slu_installStep="Checking files";
static void slu_step(const char *label){slu_installStep=label;if(slu_installProgress)slu_installProgress(label,0,0);}
static const char *slu_runningPath(const char *p){
    if(!p)return NULL;
    if(!strncmp(p,"/3ds/",5)){
        if(!strcmp(p,SLU_TARGET+5))return SLU_TARGET;
    }
    if(!strcmp(p,SLU_TARGET))return SLU_TARGET;
    return NULL;
}
/* Bounded streaming copy/hash. Verify the bytes actually read from SD. */
static bool slu_fileHash(const char *src,const char *dst,unsigned char hash[32],size_t *length){
    FILE *in=fopen(src,"rb");if(!in)return false;
    FILE *out=dst?fopen(dst,"wb"):NULL;
    if(dst&&!out){fclose(in);return false;}
    unsigned char buf[4096];size_t total=0,n;bool ok=true;struct stat st;size_t expected=stat(src,&st)==0&&st.st_size>0?(size_t)st.st_size:0;
    mbedtls_sha256_context ctx;mbedtls_sha256_init(&ctx);
    if(mbedtls_sha256_starts_ret(&ctx,0))ok=false;
    while(ok&&(n=fread(buf,1,sizeof buf,in))>0){
        if((!total&&(n<4||memcmp(buf,"3DSX",4)))||n>SLU_MAX_IMAGE-total){ok=false;break;}
        if(mbedtls_sha256_update_ret(&ctx,buf,n)||(out&&fwrite(buf,1,n,out)!=n)){ok=false;break;}
        total+=n;if(slu_installProgress)slu_installProgress(slu_installStep,total,expected);
    }
    if(ferror(in)||total<32)ok=false;
    if(ok&&mbedtls_sha256_finish_ret(&ctx,hash))ok=false;
    mbedtls_sha256_free(&ctx);
    if(fclose(in))ok=false;
    if(out){if(fflush(out))ok=false;if(fclose(out))ok=false;}
    if(!ok&&dst)remove(dst);
    if(ok)*length=total;
    return ok;
}
static bool slu_matches(const char *p,const unsigned char expected[32],size_t len){
    unsigned char h[32];size_t n=0;return slu_fileHash(p,NULL,h,&n)&&n==len&&!memcmp(h,expected,32);
}
static bool slu_readCandidate(SLUManifest *m){
    unsigned char buf[SLU_MAX_MANIFEST+1];FILE *f=fopen(SLU_MANIFEST,"rb");if(!f)return false;
    size_t n=fread(buf,1,sizeof buf,f);bool ok=!ferror(f);if(fclose(f))ok=false;
    return ok&&n<=SLU_MAX_MANIFEST&&slu_verify(buf,n,m)&&slu_newer(m,SL_VERSION)==1;
}
/* Rotate at most two known-good local copies, only after the candidate and
 * current executable verify. If a rename fails, a launchable copy remains. */
static const char *slu_recoveryPath(void){return slu_exists(SLU_BACKUP)?SLU_BACKUP:slu_exists(SLU_PREVIOUS)?SLU_PREVIOUS:NULL;}
static void slu_restorePriorBackup(void){if(!slu_exists(SLU_BACKUP)&&slu_exists(SLU_PREVIOUS))rename(SLU_PREVIOUS,SLU_BACKUP);}
static const char *slu_install(const char *target){
    SLUManifest m;unsigned char h[32],oldHash[32];size_t n=0,oldN=0;
    if(!target||strcmp(target,SLU_TARGET)||!slu_configured())return "Updater not configured or unsupported launch path";
    if(!slu_recoveryPrepare())return "Recovery folder unavailable; inspect SD";
    if(slu_exists(SLU_REJECTED))return "Archive rejected executable first";
    if(!slu_readCandidate(&m))return "Candidate signature or version rejected";
    slu_step("Checking current executable");
    if(!slu_fileHash(target,NULL,oldHash,&oldN))return "Current executable missing or invalid";
    slu_step("Copying verified update");
    if(!slu_fileHash(SLU_CANDIDATE,SLU_PART,h,&n)||n!=m.size||memcmp(h,m.hash,32)){remove(SLU_PART);return "Candidate copy failed verification";}
    slu_step("Checking staged copy");
    if(!slu_matches(SLU_PART,m.hash,m.size)){remove(SLU_PART);return "Staged copy failed verification";}
    slu_step("Rotating recovery copies");
    if(slu_exists(SLU_BACKUP)){
        unsigned char prior[32];size_t priorN=0;
        if(!slu_fileHash(SLU_BACKUP,NULL,prior,&priorN)){remove(SLU_PART);return "Prior rollback invalid; inspect SD";}
        /* Current and rollback have both been read and validated. Only the
         * third-oldest local executable may be discarded, never either of these. */
        if((slu_exists(SLU_PREVIOUS)&&remove(SLU_PREVIOUS))||rename(SLU_BACKUP,SLU_PREVIOUS)){remove(SLU_PART);return "Could not rotate rollback; unchanged";}
    }
    slu_step("Backing up current executable");
    if(rename(target,SLU_BACKUP)){slu_restorePriorBackup();remove(SLU_PART);return "Could not move original; unchanged";}
    if(!slu_matches(SLU_BACKUP,oldHash,oldN)){if(rename(SLU_BACKUP,target)==0)slu_restorePriorBackup();remove(SLU_PART);return "Backup verification failed; inspect SD";}
    slu_step("Installing executable");
    if(rename(SLU_PART,target)){
        if(rename(SLU_BACKUP,target)==0){slu_restorePriorBackup();remove(SLU_PART);return "Install failed; original restored";}
        return "Install interrupted; restore data/recovery/rollback.bak on PC";
    }
    slu_step("Verifying installed executable");
    if(!slu_matches(target,m.hash,m.size)){
        if(rename(target,SLU_REJECTED)==0&&rename(SLU_BACKUP,target)==0){slu_restorePriorBackup();return "Installed copy invalid; original restored";}
        return "Installed copy invalid; restore data/recovery/rollback.bak on PC";
    }
    remove(SLU_CANDIDATE);remove(SLU_MANIFEST);
    return NULL;
}
/* Manual rollback can be run from a working canonical executable. If it will
 * not boot, restore the .bak file using a PC. The shortcut handles healthy boots. */
static const char *slu_restore(const char *target,const char *preferred){
    unsigned char h[32];size_t n=0;
    if(!slu_recoveryPrepare())return "Recovery folder unavailable; inspect SD";
    slu_step("Checking recovery executable");
    const char *recovery=preferred?preferred:slu_recoveryPath();
    if(!target||strcmp(target,SLU_TARGET)||!recovery||(strcmp(recovery,SLU_BACKUP)&&strcmp(recovery,SLU_PREVIOUS))||!slu_exists(recovery)||(slu_exists(target)&&slu_exists(SLU_REJECTED)))return "Rollback missing or rejected file already exists";
    if(!slu_fileHash(recovery,SLU_PART,h,&n)||!slu_matches(SLU_PART,h,n)){remove(SLU_PART);return "Rollback copy invalid";}
    bool had=slu_exists(target);
    if(had&&rename(target,SLU_REJECTED)){remove(SLU_PART);return "Cannot archive current executable";}
    slu_step("Installing executable");
    if(rename(SLU_PART,target)){
        if(had)rename(SLU_REJECTED,target);
        return "Restore failed; rollback copy still available";
    }
    if(!slu_matches(target,h,n))return "Restore verification failed; rollback copy still available";
    return NULL;
}
#endif
