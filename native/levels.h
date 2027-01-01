#ifndef NATIVE_LEVELS_H
#define NATIVE_LEVELS_H

/* The game, editor and pack tools share this order. SaveHeader.level
   uses the disc order from src/main.c: D_800792A4[].file. */
static const char *const campaignLevels[]={
    "FEDSHIP","SWAMP","GUNGA","GARDEN","QUEEN","ESPA",
    "RACE","MAUL","BIGCITY","ASSAULT","FINAL"
};
enum { campaignCount=sizeof campaignLevels/sizeof campaignLevels[0] };
static const unsigned char pictureCounts[]={2,2,4,1,1,4,5,2,3,3,3};

/* SaveHeader.battle uses these stable indices; zero is the campaign and
   slot 4 is retired. Never renumber an existing replay.
   The extra ranks have their own LVLs but play on the same battlefield. */
static const char *const customLevels[]={
    NULL,"BATTLE","CANYON","RELAY",NULL,"BATTLE512","BATTLE1024","BATTLE2048"
};
static const int battleIds[]={1,5,6,7};
/* Fixed actor roles and scripted objectives: packed, outside the editor and replay tables. */
enum { riverLevelId=8, swampLevelId=9 };
static const char *const fixedLevels[]={"RIVERBANK","CHANNEL"};
static int fixedLevel(int id){return id==riverLevelId || id==swampLevelId;}
enum { customSlots=sizeof customLevels/sizeof customLevels[0],customCount=customSlots-2,
       armyCount=sizeof battleIds/sizeof battleIds[0] };
_Static_assert(riverLevelId==customSlots,"fixed levels follow the replay slots");
/* Simulation IDs, after resolving army-size aliases. A missing entry
   leaves the actor's original script in charge of the tank. */
typedef struct {int left,right,south,north,parked;} TankGround;
static inline int tankClearance(int radius){return radius<384?384:radius;}
static const TankGround tankGrounds[]={
    [1]={-11264,5120,-16384,-4096,0},
    [2]={-5120,5120,-3072,3072,0},
    [riverLevelId]={-1792,1792,5248,7680,1}
};
static inline const TankGround *tankGround(int map){
    if((unsigned)map>=sizeof tankGrounds/sizeof *tankGrounds)return NULL;
    const TankGround *g=&tankGrounds[map];
    return g->right>g->left?g:NULL;
}
static inline int tankInside(const TankGround *g,int x,int y,int r){
    return g && x>=g->left+r && x<=g->right-r && y>=g->south+r && y<=g->north-r;
}
static int customIdAt(int index){
    for(int id=1;id<customSlots;id++)
        if(customLevels[id] && index--==0)return id;
    return 0;
}
static int customMapId(int id){
    for(int i=1;i<armyCount;i++)if(id==battleIds[i])return battleIds[0];
    return id;
}
static int customLevelId(const char *base){
    for(int id=riverLevelId;id<=swampLevelId;id++)
        if(!_stricmp(base,fixedLevels[id-riverLevelId]))return id;
    for(int id=1;id<customSlots;id++)
        if(customLevels[id] && !_stricmp(base,customLevels[id]))return id;
    return 0;
}
static const char *customLevelName(int id){
    if(fixedLevel(id))return fixedLevels[id-riverLevelId];
    return (unsigned)id<customSlots?customLevels[id]:NULL;
}

/* The editor addresses the maps in one list. In the game the first
   campaignCount entries have their own page, with a separate Back row. */
static const char *const levelNames[]={
    "The Trade Federation Ship","Swamps of Naboo","Otoh Gunga","Gardens of Theed",
    "Escape from Theed","Mos Espa","Mos Espa Arena","Encounter in the Desert",
    "Coruscant","Assault on Theed","The Final Battle","Gungan battle",
    "Canyon assault","Relay defence",
    "Podrace","Space battle","Tower defence","Hangar guns","Theed river run","Lost missions","Map editor","Back"
};
enum { bonusRows=sizeof levelNames/sizeof levelNames[0]-campaignCount,
       podRow=bonusRows-8,spaceRow,defenceRow,hangarRow,riverRow,lostRow,editorRow,backRow };
_Static_assert(podRow==customCount-(armyCount-1),"bonus games");
static const char *const defenceOptions[]={"Generator catwalks","Lower hangar","Back"};
static const char *const armyOptions[]={
    "Standard (271)","Large (512)","Massive (1,024)","Maximum (2,048)","Back"
};
_Static_assert(sizeof armyOptions/sizeof *armyOptions==armyCount+1,"battle sizes");

#endif
