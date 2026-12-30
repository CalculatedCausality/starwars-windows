#ifndef NATIVE_LEVELS_H
#define NATIVE_LEVELS_H

/* The game, editor and pack tools share this order. SaveHeader.level
   uses the disc order from src/main.c: D_800792A4[].file. */
static const char *const campaignLevels[]={
    "FEDSHIP","SWAMP","GUNGA","GARDEN","QUEEN","ESPA",
    "RACE","MAUL","BIGCITY","ASSAULT","FINAL"
};
enum { campaignCount=sizeof campaignLevels/sizeof campaignLevels[0] };

/* These pack scripts reference additional spawns. Never attach them to
   the corresponding original LVLs if a pack file goes missing. */
static const char *const packedCampaign[]={
    "FEDSHIP","SWAMP","GARDEN","QUEEN","ASSAULT","FINAL"
};
static int packedCampaignLevel(const char *base){
    for(unsigned i=0;i<sizeof packedCampaign/sizeof *packedCampaign;i++)
        if(!_stricmp(base,packedCampaign[i]))return 1;
    return 0;
}

/* SaveHeader.battle uses these stable indices; zero is the campaign.
   The extra ranks have their own LVLs but play on the same battlefield. */
static const char *const customLevels[]={
    NULL,"BATTLE","CANYON","RELAY","GEONOSIS","BATTLE512","BATTLE1024","BATTLE2048"
};
static const int battleIds[]={1,5,6,7};
enum { customCount=sizeof customLevels/sizeof customLevels[0]-1,
       armyCount=sizeof battleIds/sizeof battleIds[0] };
static int customMapId(int id){
    for(int i=1;i<armyCount;i++)if(id==battleIds[i])return battleIds[0];
    return id;
}
static int customLevelId(const char *base){
    for(int id=1;id<=customCount;id++)
        if(!_stricmp(base,customLevels[id]))return id;
    return 0;
}
static const char *customLevelName(int id){
    return (unsigned)id<=customCount?customLevels[id]:NULL;
}

/* The editor addresses the maps in one list. In the game the first
   campaignCount entries have their own page, with a separate Back row. */
static const char *const levelNames[]={
    "The Trade Federation Ship","Swamps of Naboo","Otoh Gunga","Gardens of Theed",
    "Escape from Theed","Mos Espa","Mos Espa Arena","Encounter in the Desert",
    "Coruscant","Assault on Theed","The Final Battle","Gungan battle",
    "Clone Wars: Canyon assault","Clone Wars: Relay defence","Clone Wars: Geonosis",
    "Podrace","Space battle","Tower defence","Hangar guns","Model viewer","Map editor","Back"
};
enum { bonusRows=sizeof levelNames/sizeof levelNames[0]-campaignCount,
       podRow=bonusRows-7,spaceRow,defenceRow,hangarRow,galleryRow,editorRow,backRow };
_Static_assert(podRow==customCount-(armyCount-1),"bonus games");
static const char *const defenceOptions[]={"Generator catwalks","Lower hangar","Back"};
static const char *const armyOptions[]={
    "Standard (271)","Large (512)","Massive (1,024)","Maximum (2,048)","Back"
};
_Static_assert(sizeof armyOptions/sizeof *armyOptions==armyCount+1,"battle sizes");

#endif
