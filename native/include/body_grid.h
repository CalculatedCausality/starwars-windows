/* Host-only movement index. List slots run oldest first. New bodies append
 * slots; removal shifts them, so discard the index before freeing a node.
 * During updateActors only the current actor moves or resizes its body.
 * Player warps can happen at any time, so always check that body separately. */
enum { MOVE_SIDE = 128, MOVE_EXTRA = MOVE_SIDE * MOVE_SIDE, MOVE_LIMIT = 16384 };
typedef struct {
    Body *body;
    int cell, next, prev, hashNext;
} MoveEntry;
static struct {
    int head[MOVE_EXTRA+1], hash[MOVE_LIMIT], count;
    u16 population[MOVE_EXTRA+1];
    MoveEntry entry[MOVE_LIMIT+1]; /* one-based slots; zero ends a chain */
    u32 active, pages[MOVE_LIMIT/1024], blocks[MOVE_LIMIT/32];
    Body *player;
    void (*actorTouch)(void);
    void (*playerTouch)(void);
} moves;

static int moveCell(int x){
    return x < -32768 ? 0 : x > 32767 ? MOVE_SIDE-1 : (x+32768)>>9;
}
static unsigned moveHash(Body *b){
    return ((uintptr_t)b >> 4) % MOVE_LIMIT;
}
static void placeMover(int i){
    MoveEntry *e = moves.entry+i;
    Body *b = e->body;
    int cell = b==moves.player || abs(b->radius)>256 ? MOVE_EXTRA :
               moveCell(b->y)*MOVE_SIDE+moveCell(b->x);
    if(cell==e->cell)return;
    if(e->cell>=0){
        moves.population[e->cell]--;
        if(e->prev)moves.entry[e->prev].next=e->next;
        else moves.head[e->cell]=e->next;
        if(e->next)moves.entry[e->next].prev=e->prev;
    }
    e->cell=cell;
    moves.population[cell]++;
    e->prev=0;
    e->next=moves.head[cell];
    if(e->next)moves.entry[e->next].prev=i;
    moves.head[cell]=i;
}
static void refreshMover(Body *b){
    if(!moves.count || !b)return;
    for(int i=moves.hash[moveHash(b)];i;i=moves.entry[i].hashNext){
        if(moves.entry[i].body==b){
            placeMover(i);
            return;
        }
    }
}
void stopMovementIndex(void){
    moves.count=0;
    moves.actorTouch=NULL;
    moves.playerTouch=NULL;
    moves.player=NULL;
}
/* Actor bumps only change velocity/flags; player bumps change pending
 * movement. Other callbacks may even remove a body or nest a walk. */
int movementBumpSafe(void (*fn)(void)){
    return !fn || fn==moves.actorTouch || fn==moves.playerTouch;
}
/* Mark only the occupied blocks of 32 slots and pages of 32 blocks. The
 * first hit in each group clears its old mask, even after a stopped walk.
 * Unknown callbacks abandon the scan before they can start another one. */
int movementCandidates(List *list, SVec *to, int radius){
    if(!moves.actorTouch || list->count<96 || list->count>MOVE_LIMIT || abs(radius)>256)return 0;
    if(!moves.count){
        memset(moves.head,0,sizeof moves.head);
        memset(moves.population,0,sizeof moves.population);
        memset(moves.hash,0,sizeof moves.hash);
    }
    while(moves.count<list->count){
        Body *b=(Body*)(list->nodes[moves.count]+1);
        unsigned h=moveHash(b);
        int i=++moves.count;
        moves.entry[i]=(MoveEntry){.body=b,.cell=-1,.hashNext=moves.hash[h]};
        moves.hash[h]=i;
        placeMover(i);
    }
    int span=abs(radius)+256, cells[10]={MOVE_EXTRA}, nc=1;
    for(int y=moveCell(to->y-span);y<=moveCell(to->y+span);y++)
        for(int x=moveCell(to->x-span);x<=moveCell(to->x+span);x++)
            cells[nc++]=y*MOVE_SIDE+x;
    /* A pile of overlapping bodies can fill just one cell. Avoid a
     * second pass when the grid would have to visit most of the list. */
    int total=0;
    for(int c=0;c<nc;c++)total+=moves.population[cells[c]];
    if(total*2>list->count)return 0;
    moves.active=0;
    for(int c=0;c<nc;c++){
        for(int i=moves.head[cells[c]];i;i=moves.entry[i].next){
            Body *b=moves.entry[i].body;
            int reach=abs(radius+b->radius);
            if(abs(to->x-b->x)>=reach || abs(to->y-b->y)>=reach)continue;
            int slot=i-1, block=slot>>5, page=block>>5;
            u32 pageBit=1u<<page, blockBit=1u<<(block&31);
            if(!(moves.active&pageBit)){
                moves.pages[page]=0;
                moves.active|=pageBit;
            }
            if(!(moves.pages[page]&blockBit)){
                moves.blocks[block]=0;
                moves.pages[page]|=blockBit;
            }
            moves.blocks[block]|=1u<<(slot&31);
        }
    }
    return 1;
}
ListNode *nextMovementCandidate(List *list){
    if(!moves.active)return NULL;
    int page=31-__builtin_clz(moves.active);
    int block=page*32+31-__builtin_clz(moves.pages[page]);
    int bit=31-__builtin_clz(moves.blocks[block]);
    moves.blocks[block]^=1u<<bit;
    if(!moves.blocks[block]){
        moves.pages[page]^=1u<<(block&31);
        if(!moves.pages[page])moves.active^=1u<<page;
    }
    return list->nodes[block*32+bit];
}
