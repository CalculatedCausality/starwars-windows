// block bits 0..1 are guard inputs. Store skill+1 in bits 4..7 so
// the replay stands alone even when its optional rating file is lost.
// Zero means the historical fixed difficulty, including at spawn.
static void frameSkill(unsigned tick,int write){
    unsigned skill=campaignMap && rating.skill<=LAST_SKILL?rating.skill:FIRST_SKILL;
    if(restoring){
        unsigned code=inputs[tick].block>>4;
        skill=code && code<=LAST_SKILL+1?code-1:FIRST_SKILL;
    }else if(write && recording && skill!=FIRST_SKILL){
        inputs[tick].block|=(skill+1)<<4;
    }
    combatStats.skill=skill;
}
