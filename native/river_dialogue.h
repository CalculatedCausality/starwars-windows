// The speech bus plays one line at a time. A later encounter replaces
// the unspoken tail of the previous conversation.
typedef struct {int dialogue[5],line;} MissionSpeech;
typedef struct {
    MissionSpeech speech;
    SpaceVec p;
    int briefed,met,rocket,ending;
} RiverConversation;
static const SpaceVec lostCaptain={-10,19,0};
static const SpaceVec lostPickup={-8.85f,19.2f,0};
static const SpaceVec lostTroops[]={{-1.7f,4,0},{2,5,0}};
static int lostByTroops(SpaceVec p){
    return lostDistance(p,lostTroops[0])<3 || lostDistance(p,lostTroops[1])<3;
}
static void lostTalk(MissionSpeech *m,int a,int b,int c,int d){
    m->line=0;
    m->dialogue[0]=a;m->dialogue[1]=b;m->dialogue[2]=c;m->dialogue[3]=d;
    m->dialogue[4]=0;
}
static void lostSay(MissionSpeech *m){
    if(!voices[SPEECH_BUS].clip.data && m->dialogue[m->line])
        startSpeechStream(m->dialogue[m->line++],NULL);
}
static void lostBriefing(RiverConversation *m,int use){
    int troops=lostByTroops(m->p);
    int captain=lostDistance(m->p,lostCaptain)<2.8f;
    if(m->rocket){
        if(use && troops)lostTalk(&m->speech,1496,0,0,0);
        return;
    }
    if(troops && !m->briefed){
        m->briefed=1;
        lostTalk(&m->speech,16,1491,m->met?17:18,m->met?1492:1493);
    }else if(troops && use && !m->speech.dialogue[m->speech.line]){
        lostTalk(&m->speech,1495,0,0,0);
    }
    if(!captain || m->p.z>0)return;
    if(!m->briefed){
        if(!m->met || (use && !m->speech.dialogue[m->speech.line] && !voices[SPEECH_BUS].clip.data))
            lostTalk(&m->speech,19,1532,1523,0);
        m->met=1;
    }else if(use || lostDistance(m->p,lostPickup)<1.25f){
        if(m->met)lostTalk(&m->speech,1531,21,1529,0);
        else lostTalk(&m->speech,19,1528,20,1529);
        m->met=m->rocket=1;
    }
}
