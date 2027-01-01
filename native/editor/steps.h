#ifndef ED_STEPS_H
#define ED_STEPS_H

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    int op, count, question, target, steps, labels;
    const char *name;
    const char *fields[5];
    int args[5], low[5], high[5];
    unsigned editable;
} EdStep;

static inline int edSpokenArg(int op){
    return op==56?2:op==57?0:op==59?1:-1;
}

/* An ANSWER's link enumerates choices. Selecting it resumes one step
   later, except that runActorScript stops before an inline END. */
static inline void edReplyBranches(char out[96],const uint8_t *steps,int count,int i){
    const uint8_t *p=steps+4*i;
    out[0]=0;
    if(p[0] && p[0]!=255){
        int to=i+p[0];
        const char *label=to<count && (steps[4*to+1]&127)==57?"next reply":"end of replies";
        snprintf(out,96,"  %s -> %d%s",label,to,to<count?"":" [outside script]");
    }
    size_t n=strlen(out);
    if(i+1>=count || p[5]==(10|128))snprintf(out+n,96-n,"  selected: stop this frame");
    else snprintf(out+n,96-n,"  selected -> %d",i+1);
}

/* Opcode numbers, names and arities follow modding/tools/scripts.py. */
typedef struct {
    const char *name;
    int count, question;
    const char *fields[5];
} EdStepOp;

static const EdStepOp edStepOps[128] = {
    {"start",0,0,{NULL}},
    {"LABEL",0,0,{NULL}},
    {"STATE",1,0,{"State"}},
    {"GO",3,1,{"Destination","Animation","Stop within"}},
    {"ANIM",3,1,{"Turn","Animation","Keep playing"}},
    {"NEAR",3,1,{"Target","Comparison","Distance"}},
    {"SEES",3,1,{"Target","Direction","View width"}},
    {"DEAD",0,1,{NULL}},
    {"STATE_BACK",0,0,{NULL}},
    {"RUN_STATE",0,0,{NULL}},
    {"END",0,0,{NULL}},
    {"NOTHING",0,0,{NULL}},
    {"SET",2,0,{"Counter","Value"}},
    {"LESS1",1,0,{"Counter"}},
    {"MORE1",1,0,{"Counter"}},
    {"IF",3,1,{"Counter","Comparison","Value"}},
    {"CHOOSE",1,1,{"Selection method"}},
    {"CHOICE",1,0,{"Choice value"}},
    {"WORLD_SET",2,0,{"Shared counter","Value"}},
    {"WORLD_IS",2,1,{"Shared counter","Value"}},
    {"WORLD_SET_FOR",3,0,{"Shared counter","Value","Time (1/64 s)"}},
    {"SHOOT",4,0,{"Shot type","Aim width","Target","Animation"}},
    {"STRIKE",5,1,{"Target","Animation","Weapon","State after block","Attack type"}},
    {"STRIKE2",5,1,{"Target","Animation","Weapon","State after block","Attack type"}},
    {"DEFEND",4,0,{"Block angle","Target","Animation","Block strikes"}},
    {"SIDESTEP",2,1,{"Animation","Sideways speed"}},
    {"JUMP",3,1,{"Animation","Forward speed","Lift"}},
    {"DIE",1,0,{"Death type"}},
    {"HIT",1,1,{"Hit type"}},
    {"HEALTH",2,1,{"Comparison","Health"}},
    {"CLEAR_SHOT",1,1,{"Target"}},
    {"SHOT_NEAR",2,1,{"Comparison","Distance"}},
    {"SPEED",1,0,{"Speed"}},
    {"MOVES",1,0,{"Movement type"}},
    {"WEIGHT",1,0,{"Weight"}},
    {"SET_SIDE",2,0,{"Actor slot","Side"}},
    {"SIDE_IS",3,1,{"Actor slot","Comparison","Side"}},
    {"TURN_SPEED",1,0,{"Turn speed"}},
    {"ROUTE_POINT",1,0,{"Waypoint"}},
    {"SET_HEALTH",2,0,{"Operation","Health (0 resets)"}},
    {"SIZE",2,0,{"Radius","Height"}},
    {"BONE",2,0,{"Bone","Visibility"}},
    {"EFFECT",3,0,{"Effect","Mode","Bone"}},
    {"FLAG",2,0,{"Actor flag","Enabled"}},
    {"PART",2,0,{"Part slot","Activate"}},
    {"FACES",2,0,{"Face group slot","Enabled"}},
    {"TRIGGER",2,0,{"Trigger slot","Enabled"}},
    {"EMITTER",2,0,{"Sound emitter slot","Enabled"}},
    {"TIMER",0,0,{NULL}},
    {"TIME",2,1,{"Comparison","Elapsed (1/64 s)"}},
    {"SOUND",2,0,{"Sound","Distance"}},
    {"CALC",3,0,{"Counter","Operation","Value"}},
    {"ANIM2",1,0,{"Overlay animation"}},
    {"ANIM2_OVER",0,1,{NULL}},
    {"SPECIAL",3,1,{"Level effect","Parameter 1","Parameter 2"}},
    {"TOUCH",5,1,{"Target","Reach","Height","Contact type","Weapon"}},
    {"TALK",3,1,{"Camera","Animation","Prompt line"}},
    {"ANSWER",1,0,{"Reply line"}},
    {"TALK_END",0,0,{NULL}},
    {"SAY",2,0,{"Camera","Spoken line"}},
    {"DONE_SET",2,0,{"Game flag","Enabled"}},
    {"DONE",1,1,{"Game flag"}},
    {"CAMERA",1,0,{"Camera (-1 clears)"}},
    {"ASK",2,1,{"Condition","Value"}},
    {"SCENE",2,0,{"Camera (-1 clears)","Letterbox"}},
    {"PLAYER_ACT",2,0,{"Character","Actor slot"}},
    {"MAKE",2,0,{"Actor slot","Script"}},
    {"PART_ON",1,0,{"Part slot"}},
    {"PART_OFF",1,0,{"Part slot"}},
    {"FACES_ON",1,0,{"Face group slot"}},
    {"FACES_OFF",1,0,{"Face group slot"}},
    {NULL,0,0,{NULL}},
    {"DONE_ON",1,0,{"Game flag"}},
    {"DONE_OFF",1,0,{"Game flag"}},
    {"SIGHT",1,0,{"View width"}}
};

static int edStep16(const uint8_t *p) {
    return p[0] + 256 * p[1];
}

static uint32_t edStep32(const uint8_t *p) {
    return (uint32_t)edStep16(p) | ((uint32_t)edStep16(p+2) << 16);
}

static void edStepRange(EdStep *s, int i, int lo, int hi) {
    if (s->args[i] < lo || s->args[i] > hi || lo >= hi) return;
    s->low[i] = lo;
    s->high[i] = hi;
    s->editable |= 1u << i;
}

/* Keep model, spawn, dialogue and resource references fixed. Check the
   existing selectors too, before enabling related scalar parameters. */
static void edStepRanges(EdStep *s) {
    int a = s->args[0], b = s->args[1], c = s->args[2];
    switch (s->op) {
    case 2: edStepRange(s,0,0,s->labels-1); break;
    case 3: if (a>=0 && a<=20) edStepRange(s,2,0,8192); break;
    case 4: edStepRange(s,2,0,1); break;
    case 5:
        if (a<0 || a>15) break;
        edStepRange(s,1,0,5);
        edStepRange(s,2,0,32767);
        break;
    case 6: if (a>=0 && a<=16) edStepRange(s,2,0,4096); break;
    case 12: case 13: case 14: case 15: case 51:
        if (a<0 || a>=5) break;
        edStepRange(s,0,0,4);
        if (s->op==12) edStepRange(s,1,-32768,32767);
        if (s->op==15 || s->op==51) {
            edStepRange(s,1,0,s->op==15 ? 5 : 4);
            /* Random operations take rand() % (value + 1). */
            edStepRange(s,2,s->op==51 && b>=3 ? 0 : -32768,32767);
        }
        break;
    case 18: case 19: case 20:
        if (a<0 || a>=4) break;
        edStepRange(s,0,0,3);
        edStepRange(s,1,-32768,32767);
        if (s->op==20) edStepRange(s,2,0,32767);
        break;
    case 21: if (a>=0 && a<=11 && c>=0 && c<=15) edStepRange(s,1,0,4095); break;
    case 22: case 23: if (a>=0 && a<=15) edStepRange(s,3,0,s->labels-1); break;
    case 24: if (s->args[3]==1 && b>=0 && b<=15) edStepRange(s,0,0,4095); break;
    case 25: case 26:
        edStepRange(s,1,-4096,4096);
        if (s->op==26) edStepRange(s,2,0,4096);
        break;
    case 28: edStepRange(s,0,0,2); break;
    case 29: case 31: case 49:
        edStepRange(s,0,0,5);
        edStepRange(s,1,s->op==29 ? -32768 : 0,32767);
        break;
    case 32: edStepRange(s,0,-5120,5120); break;
    case 33: edStepRange(s,0,0,8); break;
    case 36:
        if (a<0 || a>=12) break;
        edStepRange(s,1,0,5);
        edStepRange(s,2,0,9);
        break;
    case 37: edStepRange(s,0,0,1024); break;
    case 39:
        edStepRange(s,0,0,4);
        edStepRange(s,1,0,32767);
        break;
    case 43: edStepRange(s,0,0,3); /* fall through */
    case 44: case 45: case 46: case 47:
        if (a>=0 && a<4) edStepRange(s,1,0,1);
        break;
    case 54:
        if (a==2) {
            s->fields[1]="Halo colour";
            edStepRange(s,1,1,5);
        } else if (a==18 && c==0) {
            /* Keep missing-key and pickup notices in their own groups. */
            edStepRange(s,1,28,35);
            edStepRange(s,1,150,182);
            if (s->editable) s->fields[1]="Message";
        }
        break;
    case 55:
        if (a<0 || a>15) break;
        edStepRange(s,1,0,8192);
        edStepRange(s,2,0,8192);
        break;
    case 60: case 61: case 72: case 73:
        /* Retarget only existing inventory operations. DONE_SET also
           needs a valid switch before either operand can change. */
        if (s->op==60) {
            if (a<0 || a>=10000 || (b!=0 && b!=1)) break;
            edStepRange(s,1,0,1);
        }
        edStepRange(s,0,51,84);
        break;
    case 62: case 64:
        edStepRange(s,0,-1,15);
        if (s->op==64 && a>=-1 && a<=15) edStepRange(s,1,0,1);
        break;
    case 74: edStepRange(s,0,0,4096); break;
    }
}

/* LVL scripts have the parameter pool immediately after the
   steps, then optional label indices. Never follow a pointer into another
   script, the directory or the level header. */
static int edStepDecode(const uint8_t *lvl, size_t length, int script, int step,
                        EdStep *single, size_t *offset, EdStep **rows) {
    if (!lvl || (!single && !rows) || length<440 || script<0 || step<0) return 0;
    uint32_t n=edStep32(lvl+32), table=edStep32(lvl+36);
    if (n>65535 || (uint32_t)script>=n || table<440 || table>length ||
        n>(length-table)/4) return 0;
    const uint8_t *dir=lvl+table;
    size_t start=edStep32(dir+4*script), stop=length;
    /* Replacing a script preserves its ID but moves its bytes. Bound the
       record by its physical neighbour and reject duplicate pointers. */
    for (uint32_t i=0;i<n;i++) {
        size_t at=edStep32(dir+4*i);
        if (at>length || (at==start && i!=(uint32_t)script)) return 0;
        if (at>start && at<stop) stop=at;
    }
    if (start<table) {
        if (stop>table) stop=table;
    } else if (start-table<4*n) return 0;
    if (start<440 || start%4 || start>stop || stop-start<12) return 0;
    const uint8_t *q=lvl+start;
    int count=edStep16(q), labels=edStep16(q+2);
    if (step>=count || count>32767 || labels>32767) return 0;
    size_t pool=edStep32(q+8), lp=edStep32(q+4);
    if (pool>stop || pool<start || pool-start!=12u+4u*count) return 0;
    if (!lp && !labels) lp=stop;
    if (lp<pool || lp>stop || (size_t)labels>(stop-lp)/2) return 0;
    for (int i=0;i<labels;i++) {
        int dest=edStep16(lvl+lp+2*i);
        if (dest>=count-1 || q[13+4*dest]!=1) return 0;
    }

    if (rows) {
        *rows=malloc((size_t)count * sizeof(EdStep));
        if (!*rows) return 0;
    }
    size_t words=0;
    for (int i=0;i<count;i++) {
        const uint8_t *p=q+12+4*i;
        int op=p[1]&127, direct=p[1]&128;
        if (op>74 || !edStepOps[op].name || (!op && i) || (!i && op)) return 0;
        const EdStepOp *cmd=&edStepOps[op];
        size_t at=start+14+4*i;
        if (direct && cmd->count>1) return 0;
        /* LABEL's two raw bytes are never a pool offset. Requiring packed
           arguments rejects partial aliases as well as repeated offsets. */
        if (!direct && cmd->count) {
            /* FINAL redirects SPECIAL 1 0 0 to STATE / RUN_STATE, leaving
               those three packed words unused before the appended states. */
            if ((size_t)edStep16(p+2)==words+3 && ((script==88 && i==130) || (script==130 && i==88)) &&
                words+3<=(lp-pool)/2 && !memcmp(lvl+pool+2*words,"\1\0\0\0\0\0",6))
                words+=3;
            if ((size_t)edStep16(p+2)!=words) return 0;
            words+=cmd->count;
            if (words>(lp-pool)/2) return 0;
            at=pool+2*edStep16(p+2);
            // choose() and talk() compare step->data directly. Even the
            // long encoding consumes pool space but uses the raw operand.
            if (op==17 || op==57) at=start+14+4*i;
        }
        int target=-1;
        if ((cmd->question || op==17 || op==57) && p[0] && p[0]!=255) {
            /* CHOOSE random/next stores its rolling choice in 'other'. */
            int mode=op==16 ? edStep16(lvl+at) : 0;
            if (mode!=5 && mode!=6) {
                target=i+p[0];
                if (target>=count) return 0;
            }
        }
        if (!rows && i!=step) continue;
        EdStep *s=rows ? *rows+i : single;
        if (offset) *offset=at;
        *s=(EdStep){.steps=count,.labels=labels};
        s->op=op;
        s->target=target;
        s->name=cmd->name;
        s->count=cmd->count;
        s->question=cmd->question;
        for (int j=0;j<cmd->count;j++) {
            int raw=edStep16(lvl+at+2*j);
            s->args[j]=raw>=32768 ? raw-65536 : raw;
            s->fields[j]=cmd->fields[j];
        }
        edStepRanges(s);
    }
    return rows ? count : 1;
}

/* Caller owns the entire array. Publish it only after the last step passes. */
static inline int edStepsRead(const uint8_t *lvl, size_t length, int script, EdStep **out) {
    if (!out) return 0;
    EdStep *rows=NULL;
    int count=edStepDecode(lvl,length,script,0,NULL,NULL,&rows);
    if (!count) free(rows);
    *out=count ? rows : NULL;
    return count;
}

static inline int edStepRead(const uint8_t *lvl, size_t length, int script, int step, EdStep *out) {
    return edStepDecode(lvl,length,script,step,out,NULL,NULL);
}

static inline int edStepSet(uint8_t *lvl, size_t length, int script, int step,
                     const int args[5], char error[160]) {
    EdStep s;
    size_t at;
    if (!error) return 0;
    error[0]=0;
    if (!args || !edStepDecode(lvl,length,script,step,&s,&at,NULL)) {
        strcpy(error,"Cannot read this script step. Check the level file.");
        return 0;
    }
    if (!s.editable) {
        strcpy(error,"This step is read-only.");
        return 0;
    }
    /* Check the other side of each boundary before writing. A corrupt
       neighbour might point its pool or label table into this script. */
    for (int i=0;i<(int)edStep32(lvl+32);i++) {
        EdStep other;
        if (i!=script && !edStepRead(lvl,length,i,0,&other)) {
            strcpy(error,"Another script has invalid offsets. Check the level file.");
            return 0;
        }
    }
    for (int i=0;i<s.count;i++) {
        if (args[i]==s.args[i]) continue;
        if (!(s.editable & (1u<<i))) {
            snprintf(error,160,"%s is read-only.",s.fields[i]);
            return 0;
        }
        if (args[i]<s.low[i] || args[i]>s.high[i]) {
            snprintf(error,160,"%s must be between %d and %d.",s.fields[i],s.low[i],s.high[i]);
            return 0;
        }
    }
    if ((s.op==51 && args[1]>=3 && args[2]<0) ||
        (s.op==39 && args[0]>=3 && args[1]<0)) {
        strcpy(error,"Enter zero or a positive value for a random operation.");
        return 0;
    }
    for (int i=0;i<s.count;i++) {
        if (args[i]==s.args[i]) continue;
        uint16_t value=(uint16_t)args[i];
        lvl[at+2*i]=(uint8_t)value;
        lvl[at+2*i+1]=(uint8_t)(value>>8);
    }
    return 1;
}
#endif
