enum { DR_SIZE,DR_WHERE,DR_ADD,DR_MIX=DR_ADD+DR_TYPES,DR_CLEAR,DR_RESUME,DR_BACK,DR_ROWS };
static const int drillSizes[]={8,32,128,512,1024,2048,4096};
static int drillBatch=1,drillAhead=1;
static char drillStats[80]="No test droids",drillReport[80];

static const char *drillOption(int i){
    static char batch[40];
    static const char *const labels[DR_ROWS]={
        [DR_ADD]="Add battle droids","Add droidekas","Add Vultures","Add mixed squads",
        "Clear test droids","Resume","Back"
    };
    if(i==DR_SIZE){
        snprintf(batch,sizeof batch,"Batch size: %d",drillSizes[drillBatch]);
        return batch;
    }
    if(i==DR_WHERE)return drillAhead?"Place: Ahead of me":"Place: Across level";
    return labels[i];
}
static void drillMeasure(void){
    if(!drill)return;
    int alive=0,groups=0,last=-1;
    for(int i=0;i<drill->count;i++){
        const DrillUnit *u=drill->units+i;
        if(!drillAlive(u))continue;
        alive++;
        if(u->first!=last){last=u->first;groups++;}
    }
    int n=snprintf(drillStats,sizeof drillStats,"Test droids: %d    Squads: %d",alive,groups);
    if(drill->fps>0)snprintf(drillStats+n,sizeof drillStats-n,"    %.1f FPS",drill->fps);
}
static void drillChoose(int direction){
    menuDirty=1;
    menuNotice=NULL;
    if(menuRow==DR_SIZE){
        int n=sizeof drillSizes/sizeof *drillSizes;
        drillBatch=(drillBatch+n+direction)%n;
    }else if(menuRow==DR_WHERE)drillAhead=!drillAhead;
    else if(menuRow==DR_CLEAR){
        drillRemoveAll();
        menuNotice="Test droids cleared.";
    }else{
        int want=drillSizes[drillBatch],added=0,missing=0;
        int mixed=menuRow==DR_MIX;
        int ranks=mixed && battlefield==1 && !drillAhead && want>=2048;
        // Keep room for rifle squads between the large hulls and patrols.
        int heavy=ranks?2048:want;
        // Place the largest hulls first. If space runs out, report exactly
        // how many actors entered the game, even for a partial mixed batch.
        for(int k=DR_VULTURE;k>=DR_RIFLE;k--){
            if(!mixed && menuRow!=DR_ADD+k)continue;
            int batch=k==DR_VULTURE?heavy/8:k==DR_ROLLER?heavy/4:want-added;
            int n=drillAdd(k,mixed?batch:want,drillAhead,ranks);
            if(n<0)missing=1;
            else added+=n;
        }
        snprintf(drillReport,sizeof drillReport,"Added %d of %d.%s",added,want,
            missing?" Check the original droid files.":
            drill && drill->count==DR_LIMIT?" Clear droids to add more.":
            added<want?" No more room here.":"");
        menuNotice=drillReport;
        printf("Performance Test: %s %s %s\n",drillOption(menuRow),drillOption(DR_WHERE),drillReport);
    }
    drillMeasure();
}
