// The EU score follows the campaign. It never writes the live combat
// difficulty (gameDifficulty / combatStats.skill) used by old input replays.
enum { FIRST_SKILL=4, LAST_SKILL=9, UNKNOWN_SKILL=10 };
typedef struct {
    unsigned first,next,skill,deaths,loads;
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
    // Without deaths each win adds one, up to nine. With a death the
    // progression stops at the skill reached on that attempt.
    if(r->skill!=UNKNOWN_SKILL && (r->skill<FIRST_SKILL || r->skill>highest ||
       (!r->deaths && r->skill!=highest)))return 0;
    for(unsigned i=0;i<campaignCount;i++){
        if(i<r->first || i>=level){
            if(r->seconds[i] || r->skills[i])return 0;
        }else if(r->seconds[i]>UINT_MAX/30 ||
                 r->skills[i]!=(r->skill==UNKNOWN_SKILL?0:min(FIRST_SKILL+i,r->skill)))return 0;
    }
    return 1;
}
static void ratingEntry(void){
    printf("Rating entry %u: skill %u deaths %u loads %u\n",rating.next,rating.skill,rating.deaths,rating.loads);
}
static CampaignRating resultRating(int win){
    CampaignRating r=rating;
    CHECK(campaignMap && validRating(&r,D_800B6AD4));
    // actor6.c counts deaths. A failed objective by itself is not a death.
    if(combatStats.deaths && r.deaths<UINT_MAX)r.deaths++;
    if(win){
        r.seconds[r.next]=ticks/30;
        if(r.skill!=UNKNOWN_SKILL){
            r.skills[r.next]=r.skill;
            // level.c: recordLevelWinAndAdjustDifficulty, after storing the row.
            // The native campaign starts at four and never lowers it.
            if(!r.deaths && r.skill<LAST_SKILL)r.skill++;
        }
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
