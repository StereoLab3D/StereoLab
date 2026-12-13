#pragma once
/* Render-thread updater UI. The network worker owns verification and transfer;
 * only its joined snapshot and atomic byte counters are read here. */
static bool sluu_open,sluu_lightHeld,sluu_initialized,sluu_staged,sluu_checked;
static int sluu_focus=1,sluu_pressed=-1;
static bool sluu_touch,sluu_stagedKnown;
/* Session-local dismissal of the splash notice, not the Inbox entry.
 * A different signed version or a newly staged state is still announced. */
static char sluu_dismissedVersion[48];
static bool sluu_dismissedStaged,sluu_dismissedRequired;
static char sluu_dismissedChannel[8];
static bool sluu_lightFromInbox,sluu_lightArmed;
static unsigned sluu_seenSerial;
static u64 sluu_nextCheck;
static SLUManifest sluu_stageManifest;
static char sluu_error[80];
static void sluu_init(void){
    if(sluu_initialized)return;
    sluu_initialized=true;sluu_nextCheck=osGetTime()+3000;
    sluu_staged=slu_configured()&&slu_exists(SLU_CANDIDATE)&&slu_readCandidate(&sluu_stageManifest);
    if(sluu_staged)sluu_stagedKnown=true;
    else if(slu_configured()&&(slu_exists(SLU_CANDIDATE)||slu_exists(SLU_MANIFEST)))
        snprintf(sluu_error,sizeof sluu_error,"Incomplete staged update; archive on PC");
}
static void sluu_sync(void){
    if(sluu_seenSerial==slu_uiSerial)return;
    sluu_seenSerial=slu_uiSerial;
    sluu_pressed=-1;sluu_touch=false;
    if(slu_uiJob==11){sluu_checked=slu_uiOK;}
    if(slu_uiJob==12&&slu_uiOK){
        sluu_staged=slu_exists(SLU_CANDIDATE)&&slu_readCandidate(&sluu_stageManifest);
        sluu_stagedKnown=sluu_staged;
        if(!sluu_staged)snprintf(sluu_error,sizeof sluu_error,"Staged update could not be reopened");
        sluu_focus=1;sluu_pressed=-1;
    }
    if(slu_uiOK&&(slu_uiJob!=12||sluu_staged))sluu_error[0]=0;
    else if(!slu_uiOK)snprintf(sluu_error,sizeof sluu_error,"%s",slu_uiNotice);
}
static bool sluu_start(int job){
    if(!slu_configured()||slf_busy())return false;
    slf_quietNext=true;bool ok=slf_start(job);slf_quietNext=false;
    if(ok){sluu_error[0]=0;sluu_nextCheck=osGetTime()+600000;}
    else snprintf(sluu_error,sizeof sluu_error,"Could not start update check or download");
    return ok;
}
static int sluu_policy(const SLUManifest *m){return m->required?3:!strcmp(m->channel,"test")?4:2;}
static int sluu_lightState(void){
    if(sluu_stagedKnown)return sluu_policy(&sluu_stageManifest);
    if(slu_uiAvailable)return sluu_policy(&slu_uiManifest);
    return 0;
}
static const SLUManifest *sluu_pending(void){
    return sluu_stagedKnown?&sluu_stageManifest:slu_uiAvailable?&slu_uiManifest:NULL;
}
static bool sluu_splashLight(void){
    const SLUManifest *m=sluu_pending();
    return m&&(strcmp(m->version,sluu_dismissedVersion)||sluu_stagedKnown!=sluu_dismissedStaged||m->required!=sluu_dismissedRequired||strcmp(m->channel,sluu_dismissedChannel));
}
static void sluu_dismiss(void){
    const SLUManifest *m=sluu_pending();
    if(!m)return;
    snprintf(sluu_dismissedVersion,sizeof sluu_dismissedVersion,"%s",m->version);
    sluu_dismissedStaged=sluu_stagedKnown;sluu_dismissedRequired=m->required;snprintf(sluu_dismissedChannel,sizeof sluu_dismissedChannel,"%s",m->channel);
}
static bool sluu_lightHit(int x,int y,bool inbox){
    return inbox?x>=126&&x<145&&y>=39&&y<62:x>=148&&x<168&&y>=12&&y<36;
}
static int sluu_buttonHit(int x,int y){if(y<193||y>=220)return -1;return x>=85&&x<155?0:x>=165&&x<235?1:-1;}
static void sluu_show(void){sluu_open=true;sluu_focus=1;sluu_pressed=-1;sluu_touch=false;slh_resetClock();sl_gpu_idle();slload_artFor(0);}
static void sluu_close(void){sluu_open=false;sluu_pressed=-1;sluu_touch=false;slh_resetClock();slload_end();}
/* Returns true only for a deliberate install confirmation. The caller sets
 * updateAction and exits through the existing verified shutdown installer. */
static bool sluu_activate(int id,bool canInstall){
    if(slf_updateBusy()){if(id==1)slf_updateCancel();return false;}
    if(id==1){sluu_dismiss();sluu_close();return false;}
    if(id!=0)return false;
    if(!slu_configured()){sluu_close();return false;}
    if(sluu_staged){if(canInstall&&!slf_busy())return true;snprintf(sluu_error,sizeof sluu_error,"%s",slf_busy()?"Network busy; try again":"Use the standard StereoLab launch path");return false;}
    if(slf_busy()){snprintf(sluu_error,sizeof sluu_error,"Network busy; try again");return false;}
    sluu_start(slu_uiAvailable?12:11);return false;
}
/* Called only on unobstructed Home, after slf_poll. Returns true when input
 * was consumed, with installRequested set for the affirmative action. */
static bool sluu_input(u32 down,u32 held,u32 up,bool canInstall,bool inboxOpen,bool *installRequested){
    sluu_init();sluu_sync();*installRequested=false;
    if(!sluu_open){
        if(slu_configured()&&!sluu_staged&&!slf_busy()&&osGetTime()>=sluu_nextCheck){
            sluu_nextCheck=osGetTime()+600000;sluu_start(11);
        }
        bool light=inboxOpen?sluu_lightState()>=2:sluu_splashLight();
        if(sluu_lightHeld){
            if(inboxOpen!=sluu_lightFromInbox||!light)sluu_lightArmed=false;
            if(held&KEY_TOUCH){touchPosition t;hidTouchRead(&t);if(!sluu_lightHit(t.px,t.py,inboxOpen))sluu_lightArmed=false;}
            if(up&KEY_TOUCH){bool open=sluu_lightArmed;sluu_lightHeld=sluu_lightArmed=false;if(open)sluu_show();}
            else if(!(held&KEY_TOUCH)){sluu_lightHeld=sluu_lightArmed=false;}
            return true;
        }
        if(light&&(down&KEY_TOUCH)){touchPosition t;hidTouchRead(&t);if(sluu_lightHit(t.px,t.py,inboxOpen)){sluu_lightHeld=sluu_lightArmed=true;sluu_lightFromInbox=inboxOpen;return true;}}
        if(inboxOpen&&light&&(held&KEY_L)&&(down&KEY_X)){sluu_show();return true;}
        return false;
    }
    bool busy=slf_updateBusy();
    if(down&KEY_B){sluu_activate(1,canInstall);return true;}
    if(down&(KEY_DLEFT|KEY_DRIGHT))sluu_focus=1-sluu_focus;
    if(down&KEY_A){sluu_pressed=busy&&sluu_focus==0?-1:sluu_focus;sluu_touch=false;}
    if(down&KEY_TOUCH){touchPosition t;hidTouchRead(&t);sluu_pressed=sluu_buttonHit(t.px,t.py);if(busy&&sluu_pressed==0)sluu_pressed=-1;sluu_touch=true;if(sluu_pressed>=0)sluu_focus=sluu_pressed;}
    if(sluu_touch&&(held&KEY_TOUCH)&&sluu_pressed>=0){touchPosition t;hidTouchRead(&t);if(sluu_buttonHit(t.px,t.py)!=sluu_pressed)sluu_pressed=-1;}
    if((sluu_touch&&(up&KEY_TOUCH))||(!sluu_touch&&(up&KEY_A))){
        int id=sluu_pressed;sluu_pressed=-1;sluu_touch=false;
        if(id>=0&&(!busy||id==1))*installRequested=sluu_activate(id,canInstall);
    }
    return true;
}
static void sluu_button(int id,const char *label,bool enabled){
    int x=id?165:85;bool pressed=enabled&&sluu_pressed==id,selected=enabled&&sluu_focus==id;
    if(uiReady[7])drawUiCrop(7,(pressed?3:selected?1:0)*75,0,70,27,x,193,.99f);
    else C2D_DrawRectSolid(x,193,.99f,70,27,selected?blue:cream);
    printCentered(label,x+37,202,.999f,.34f,!enabled?C2D_Color32(135,135,135,255):pressed?white:dark);
}
static void sluu_line(const char *s,float y){
    /* Keep long network errors and version strings within the window. */
    slload_text(s,y+5,.35f);
}
static void sluu_panel(void){
    if(!slload_artReady){if(uiReady[6])drawFilterWindow(47,42,226,183,.963f);else {C2D_DrawRectSolid(47,42,.963f,226,183,cream);C2D_DrawRectSolid(47,42,.964f,226,33,blue);}return;}
    /* Same authored no-antenna loading window. Stretch only the center
       strip to leave room for the standard confirmation buttons. */
    slload_crop(&slload_art,256,256,0,0,226,61,47,18,.96f);
    Tex3DS_SubTexture sub={226,83,0,1-61/256.f,226/256.f,1-144/256.f};
    C2D_Image im={&slload_art,&sub};C2D_DrawImageAt(im,47,79,.96f,NULL,1,117/83.f);
    slload_crop(&slload_art,256,256,0,144,226,29,47,196,.96f);
}
static void sluu_draw(bool inboxOpen){
    if(!sluu_initialized)return;
    int state=sluu_lightState();
    bool light=inboxOpen?state>=2:sluu_splashLight();
    if(!light&&!sluu_open)return;
    C2D_Flush();C3D_SetScissor(GPU_SCISSOR_DISABLE,0,0,0,0);C3D_DepthTest(false,GPU_ALWAYS,GPU_WRITE_COLOR);
    if(light&&!sluu_open){int x=inboxOpen?135:156,y=inboxOpen?50:23;wpu_disc(x,y,6,state==3?C2D_Color32(190,60,58,255):state==4?C2D_Color32(67,135,169,255):C2D_Color32(197,155,45,255),.995f);wpu_disc(x-2,y-2,2,C2D_Color32(255,255,255,180),.996f);}
    if(!sluu_open)return;
    C2D_DrawRectSolid(0,0,.94f,320,240,C2D_Color32(0,0,0,85));
    sluu_panel();
    printTextZ("SOFTWARE UPDATE",58,50,.98f,.47f,white);
    bool busy=slf_updateBusy();char line[80];unsigned phase=__atomic_load_n(&slu_transferPhase,__ATOMIC_ACQUIRE);const SLUManifest *m=sluu_staged?&sluu_stageManifest:slu_uiAvailable?&slu_uiManifest:NULL;
    const char *title=busy?(slf_job==12?(phase==SLU_PHASE_PATCH?"Downloading patch":phase==SLU_PHASE_REBUILD?"Rebuilding update":phase==SLU_PHASE_VERIFY?"Verifying update":phase==SLU_PHASE_FULL?"Downloading update":"Preparing update"):(phase==SLU_PHASE_CHECK_BETA?"Checking beta access":phase==SLU_PHASE_CHECK_BASE?"Checking installed file":"Checking release manifest")):sluu_staged?"Update ready":m?"Pending update":!slu_configured()?"Updater not configured":sluu_error[0]?"Update unavailable":sluu_checked?"Up to date":"Check for updates?";
    float tw=sl12_width(title);sl12_draw(title,160-tw*.5f,89,261,C2D_Color32(37,37,37,255),.988f);
    if(m){char display[sizeof m->version];snprintf(display,sizeof display,"%s",m->version);if(m->parts[3]==0&&m->parts[4]==0&&m->parts[5]==0)snprintf(display,sizeof display,"%lu.%lu.%lu",(unsigned long)m->parts[0],(unsigned long)m->parts[1],(unsigned long)m->parts[2]);snprintf(line,sizeof line,"Version %.38s",display);sluu_line(line,96);bool patch=!sluu_staged&&slu_uiPatchHint&&(!busy||phase==SLU_PHASE_PREPARE||phase==SLU_PHASE_PATCH);snprintf(line,sizeof line,"%s / %s %.2f MB",m->required?"Required":!strcmp(m->channel,"test")?"Beta":"Optional",patch?"patch":sluu_staged?"installed":"full",(patch?slu_uiPatchHint:m->size)/1000000.0);sluu_line(line,113);}
    if(busy){
        uint32_t done=__atomic_load_n(&slu_progressBytes,__ATOMIC_ACQUIRE),total=__atomic_load_n(&slu_progressTotal,__ATOMIC_ACQUIRE);
        if(total&&done>total)done=total;
        if(slf_job==12&&total){snprintf(line,sizeof line,"%u%%  /  %.2f of %.2f MB",(unsigned)((uint64_t)done*100/total),done/1000000.0,total/1000000.0);sluu_line(line,143);}
        else if(slf_job==12&&phase==SLU_PHASE_PATCH){snprintf(line,sizeof line,"%.2f MB received",done/1000000.0);sluu_line(line,143);}
        else sluu_line("Preparing...",143);
        static unsigned lastPhase=999;static u64 rateAt;static uint32_t rateBytes;static unsigned rate;
        u64 now=osGetTime();if(lastPhase!=phase||done<rateBytes){lastPhase=phase;rateAt=now;rateBytes=done;rate=0;}
        if(now-rateAt>=1500){rate=(unsigned)((uint64_t)(done-rateBytes)*1000/(now-rateAt));rateBytes=done;rateAt=now;}
        if(rate&&total>done&&(phase==SLU_PHASE_PATCH||phase==SLU_PHASE_FULL)){unsigned eta=(total-done)/rate;snprintf(line,sizeof line,"%.1f KB/s / ~%u:%02u left",rate/1000.0,eta/60,eta%60);sluu_line(line,128);}
        if(slload_artReady)slload_crop(&slload_art,256,256,0,176,SL_LOAD_TRACK_W,19,SL_LOAD_TRACK_X,156+SL_LOAD_Y_OFFSET,.91f);
        else C2D_DrawRectSolid(SL_LOAD_TRACK_X,156+SL_LOAD_Y_OFFSET,.91f,SL_LOAD_TRACK_W,19,cream);
        int a,b;slload_span(osGetTime(),slf_job==12?(int)done:0,slf_job==12?(int)total:0,&a,&b);slload_fill(a,b);
        sluu_button(0,"WAIT",false);sluu_button(1,"CANCEL",true);
    }else{
        if(sluu_error[0]){sluu_line(sluu_staged?"Retry installation?":m?"Retry download?":"Retry update check?",137);sluu_line(sluu_error,151);}
        else if(sluu_staged){sluu_line("Install and return to Homebrew?",137);sluu_line("Previous version will be backed up.",151);}
        else if(m){sluu_line(m->required?"Download required update?":!strcmp(m->channel,"test")?"Download beta update?":"Download optional update?",137);sluu_line(slu_uiPatchHint?"Full download if patch fails.":"You can download it later.",151);}
        else if(!slu_configured()){sluu_line("Configure release host and key",137);sluu_line("on your PC first.",151);}
        else sluu_line("Check the signed release server?",145);
        sluu_button(0,"YES",slu_configured());sluu_button(1,"NO",true);
    }
}
