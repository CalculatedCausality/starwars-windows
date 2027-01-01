enum { FIRST_SKILL=4, LAST_SKILL=9, UNKNOWN_SKILL=10 };
// src/level.c: record the completed level before increasing skill.
static unsigned winningSkill(unsigned skill,unsigned deaths){
    if((deaths<3 && skill<FIRST_SKILL) || deaths==0)
        return skill<LAST_SKILL?skill+1:skill;
    return skill;
}
// SLES_020.34 reads and resets the per-level counter but never raises it.
// Owner, 2 Jan 2027: "Ease off after deaths" enables this unused rule.
static unsigned levelReductions(unsigned deaths){
    return (deaths>=3)+(deaths>=7);
}
typedef struct {
    // Little-endian Windows and Wasm: both level indices used only their
    // low halves. Older histories start with zero per-level counters.
    unsigned short first,levelDeaths,next,reductions;
    unsigned skill,deaths,loads;
    unsigned seconds[campaignCount],skills[campaignCount];
} CampaignRating;
enum { ratingChars=2*sizeof(CampaignRating) };
_Static_assert(sizeof(CampaignRating)==108,"Windows rating layout");
static CampaignRating rating,endingRating;

// [first,next) records wins, even if a level took less than one second.
// Skipped levels and saves without history must never earn a full rating.
static CampaignRating startRating(unsigned level,int newGame){
    return (CampaignRating){.first=level,.next=level,
        .skill=(!level && newGame)?FIRST_SKILL:UNKNOWN_SKILL};
}
static int validRating(const CampaignRating *r,unsigned level){
    if(level>campaignCount || r->next!=level || r->first>level || r->first>=campaignCount ||
       r->skill>UNKNOWN_SKILL || (r->first && r->skill!=UNKNOWN_SKILL))return 0;
    unsigned highest=min(FIRST_SKILL+level,LAST_SKILL);
    if(r->levelDeaths>r->deaths || (level==campaignCount && r->levelDeaths) ||
       r->reductions!=(r->skill==UNKNOWN_SKILL?0:levelReductions(r->levelDeaths)))return 0;
    if(r->skill!=UNKNOWN_SKILL && (r->skill>highest ||
       (!r->deaths && r->skill!=highest)))return 0;
    unsigned previous=FIRST_SKILL,spent=0;
    for(unsigned i=0;i<campaignCount;i++){
        if(i<r->first || i>=level){
            if(r->seconds[i] || r->skills[i])return 0;
        }else{
            if(r->seconds[i]>UINT_MAX/30)return 0;
            if(r->skill==UNKNOWN_SKILL){
                if(r->skills[i])return 0;
                continue;
            }
            unsigned s=r->skills[i];
            if(i && !spent && s>previous)previous=winningSkill(previous,0);
            else if(i && !spent && s==previous && s<LAST_SKILL)spent=1;
            if(s>previous || previous-s>2)return 0;
            spent+=previous-s==2?7:previous-s==1?3:0;
            previous=s;
        }
    }
    if(r->skill!=UNKNOWN_SKILL){
        if(spent>r->deaths-r->levelDeaths)return 0;
        // Old saves counted deaths across the whole game without saying
        // which level. The last win could still have been clean, with all
        // deaths on the current level.
        if(level && level<campaignCount && !spent &&
           r->skill+r->reductions==winningSkill(previous,0))return 1;
        unsigned entry=level?winningSkill(previous,r->deaths-r->levelDeaths):previous;
        if(r->skill!=(entry>r->reductions?entry-r->reductions:0))return 0;
    }
    return 1;
}
static void ratingEntry(void){
    printf("Rating entry %u: skill %u deaths %u loads %u\n",rating.next,rating.skill,rating.deaths,rating.loads);
}
// The child process receives a snapshot, never an increment: a failed
// launch, repeated load or an already-saved death cannot count twice.
static void keepLevelDeaths(CampaignRating *r,unsigned count){
    if(count<=r->levelDeaths)return;
    unsigned extra=count-r->levelDeaths;
    r->deaths+=min(extra,UINT_MAX-r->deaths);
    r->levelDeaths=count;
    if(r->skill!=UNKNOWN_SKILL){
        unsigned reductions=levelReductions(count);
        unsigned drop=reductions-r->reductions;
        r->skill-=min(r->skill,drop);
        r->reductions=reductions;
    }
}
static unsigned retrySnapshot(void){
    unsigned count=rating.levelDeaths;
    // actor6.c counts the death. An escort failure alone does not count.
    if(combatStats.deaths && count<USHRT_MAX)count++;
    return (rating.next<<16)|count;
}
static void applyRetry(CampaignRating *r,unsigned snapshot){
    if((snapshot>>16)==r->next)keepLevelDeaths(r,snapshot&0xffff);
}
static CampaignRating resultRating(int win){
    CampaignRating r=rating;
    CHECK(campaignMap && validRating(&r,D_800B6AD4));
    applyRetry(&r,retrySnapshot());
    if(win){
        r.seconds[r.next]=ticks/30;
        if(r.skill!=UNKNOWN_SKILL){
            r.skills[r.next]=r.skill;
            r.skill=winningSkill(r.skill,r.deaths);
        }
        r.levelDeaths=r.reductions=0;
        r.next++;
    }
    return r;
}
static int finalRating(const CampaignRating *r){
    if(r->next!=campaignCount || r->skill==UNKNOWN_SKILL)return -1;
    // level.c: calculateFinalSkillRating. The boundaries are exclusive.
    unsigned penalty=(r->loads>5)+(r->loads>15)+(r->loads>40)+(r->loads>80)+(r->loads>100);
    return r->skill>penalty?(int)(r->skill-penalty):0;
}
