enum { FIRST_SKILL=4, LAST_SKILL=9, UNKNOWN_SKILL=10 };
// src/level.c: record the completed level before increasing skill.
static unsigned winningSkill(unsigned skill,unsigned deaths){
    if((deaths<3 && skill<FIRST_SKILL) || deaths==0)
        return skill<LAST_SKILL?skill+1:skill;
    return skill;
}
// SLES_020.34 reads and resets the per-level counter but never raises it.
// Owner, 2 Jan 2027: "Ease off after deaths" enables this unused rule.
static unsigned levelReductions(unsigned failures){
    return (failures>=3)+(failures>=7);
}
typedef struct {
    // Little-endian Windows and Wasm: both level indices used only their
    // low halves. Older histories start with zero per-level counters.
    unsigned short first,levelDeaths,next,failures;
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
    if(r->levelDeaths>r->deaths || (level==campaignCount && r->failures) ||
       r->failures>7 || r->failures<min(7,r->levelDeaths))return 0;
    unsigned previous=FIRST_SKILL,priorDeaths=r->deaths-r->levelDeaths;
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
            // Earlier levels store the finishing skill, but neither the
            // number of objective failures nor the timing of deaths.
            unsigned low=i?winningSkill(previous,priorDeaths):previous;
            unsigned high=i?winningSkill(previous,0):previous;
            if(s>high || s+2<low)return 0;
            previous=s;
        }
    }
    if(r->skill!=UNKNOWN_SKILL){
        unsigned reductions=levelReductions(r->failures);
        // Old saves counted deaths across the whole game without saying
        // which level. The last win could still have been clean, with all
        // deaths on the current level.
        if(level && level<campaignCount &&
           r->skill+reductions==winningSkill(previous,0))return 1;
        unsigned entry=level?winningSkill(previous,priorDeaths):previous;
        if(r->skill!=(entry>reductions?entry-reductions:0))return 0;
    }
    return 1;
}
static void ratingEntry(void){
    printf("Rating entry %u: skill %u deaths %u loads %u\n",rating.next,rating.skill,rating.deaths,rating.loads);
}
// The child process receives a snapshot, never an increment: a failed
// launch, repeated load or an already-saved death cannot count twice.
static unsigned retrySnapshot(void){
    unsigned deaths=rating.levelDeaths,failures=rating.failures;
    if(combatStats.deaths && deaths<USHRT_MAX)deaths++;
    // Only the first seven attempts affect easing. A death may also
    // trigger a failed objective in the same attempt.
    if((combatStats.deaths || levelFailed()) && failures<7)failures++;
    if(!failures)return 0;
    return ((unsigned)rating.next<<24)|(failures<<16)|deaths;
}
static void applyRetry(CampaignRating *r,unsigned snapshot){
    if((snapshot>>24)!=r->next)return;
    unsigned deaths=snapshot&0xffff,failures=(snapshot>>16)&255;
    if(deaths>r->levelDeaths){
        unsigned extra=deaths-r->levelDeaths;
        r->deaths+=min(extra,UINT_MAX-r->deaths);
        r->levelDeaths=deaths;
    }
    if(failures>r->failures){
        unsigned drop=levelReductions(failures)-levelReductions(r->failures);
        if(r->skill!=UNKNOWN_SKILL)r->skill-=min(r->skill,drop);
        r->failures=failures;
    }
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
        r.levelDeaths=r.failures=0;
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
