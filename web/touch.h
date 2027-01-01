/* A worker may switch from the title to a movie, play, a scripted reply,
   a gun or a pause menu without changing URL. Publish the mode that was
   actually drawn. Touch and physical controls use the same game handlers. */
static const char *webControlMode(void){
    if(moviePlaying)return "movie";
    if(circuit.ready)return podMenuOpen()?"choices":"race";
    if(river.ready)return riverMenu()?"choices":"river";
    const char *lost=lostControlMode();
    if(lost)return lost;
    if(sortie.ready){
        if(sortie.page!=SB_FLIGHT)return "choices";
        return sortie.match.ship[sortie.seat].mode==SPACE_FOOT?"boarding":"flight";
    }
    if(td.ready){
        if(td.paused || td.match.phase==TD_LOST)return "choices";
        if(td.mounted)return "gun";
        if(td.match.mode==TD_GUNS)return "hangar";
        return td.match.phase==TD_PLAN?"build":"wave";
    }
    if(menuPage==LOADING)return "loading";
    if(menuPage==CREDITS || menuPage==RATING)return "continue";
    if(menuPage==INVENTORY_MENU)return "inventory";
    if(menuPage==SHIP_LOG)return "log";
    if(liveLoss)return "choices";
    if(menuPage)return "menu";
    if(D_800B84F4.asks)return "reply";
    if(D_8007774C==INPUT_TALK || (D_8007A7A8 && D_8007A7A8->mode!=PLAYER_PLAYS))return "scene";
    if(channelAboard())return "stap";
    const char *field=fieldControlMode();
    return field?field:"walk";
}
void webControls(void){
    const char *mode=webControlMode();
    int rows=liveLoss || !strcmp(mode,"menu")?menuRows():0;
    static const char *last;
    static int page,selected,originalTitle,canLoad,started,size,ahead;
    static char message[160];
    const char *note=rows && menuNotice?menuNotice:"";
    if(mode==last && (!rows || (page==menuPage && selected==menuRow && originalTitle==titleScreen &&
        canLoad==hasSave && started==drillStarted && size==drillBatch && ahead==drillAhead &&
        !strcmp(message,note))))return;
    last=mode;page=menuPage;selected=menuRow;originalTitle=titleScreen;
    canLoad=hasSave;started=drillStarted;size=drillBatch;ahead=drillAhead;
    snprintf(message,sizeof message,"%s",note);
    EM_ASM({
        const mode=UTF8ToString($0);
        if(self.controls?.mode!==mode)self.touchTaps.clear();
        self.controls=({type:"controls",mode,rows:[],page:$1,row:$2,title:!!$3,note:UTF8ToString($4)});
    },mode,rows?page:0,rows?selected:0,rows && page==ROOT_MENU && titleScreen,message);
    for(int i=0;i<rows;i++){
        EM_ASM({
            self.controls.rows.push({label:UTF8ToString($0),y:$1,disabled:!!$2});
        },menuText(i),rowTop()+i*rowStep()+rowStep()/2,menuDisabled(i));
    }
    if(fixedLevel(menuBattle))EM_ASM({
        self.controls.nativePause=true;
        self.controls.objective=UTF8ToString($0);
    },mode && menuPage==ROOT_MENU?lostObjective():"");
    EM_ASM({self.postMessage(self.controls);});
}
