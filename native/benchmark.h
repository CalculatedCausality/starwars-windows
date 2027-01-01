// Headless after normal scene setup. No player input, drawing or waveOut.
// Sample outside the timer; peaks are batch-boundary observations only.
typedef struct { int actors,combatants,shots,bodies; } BenchCounts;

static BenchCounts benchmarkCounts(void){
    BenchCounts c={actors.count,0,0,bodies.count};
    for(ListNode *n=actors.first;n;n=n->next){
        Actor *a=(Actor*)(n+1);
        // Proxy for living combatants: non-player actors on either team.
        if(a->health>0 && !(a->flags&ACTOR_PLAYER) && a->body &&
           (a->body->side==1 || a->body->side==2))c.combatants++;
    }
    for(Shot *s=activeShots;s;s=s->next)c.shots++;
    return c;
}

static void benchmarkTicks(unsigned count){
    for(unsigned i=0;i<count;i++){
        advanceMoving();runTick(0,0,0);audioTick();
        // Never benchmark an idle death screen or a finished mission.
        if(D_800B7818 || D_8007A7A8->dead || D_800B6AD8==3){
            fprintf(stderr,"Benchmark stopped at tick %u: errors=%d dead=%d won=%d\n",
                    ticks,D_800B7818,!!D_8007A7A8->dead,D_800B6AD8==3);
            exit(1);
        }
    }
}

static int benchmarkTracing(void){
    return breakTrace || shockTrace || encounterTrace.last || traceDialogue || getenv("TPM_TANK_TRACE") ||
           getenv("TPM_SQUAD_TRACE") || getenv("TPM_FIGHTER_TRACE") ||
           getenv("TPM_ITEM_TRACE") || getenv("TPM_SPIDER_TRACE");
}

static void benchmarkSimulation(unsigned duration){
    enum { WARMUP=60, BATCH=30 };
    LARGE_INTEGER freq,start,end;
    CHECK(duration && !ticks && !device && !recording && !route);
    CHECK(QueryPerformanceFrequency(&freq) && freq.QuadPart>0);
    benchmarkTicks(WARMUP);
    BenchCounts first=benchmarkCounts(),peak=first,last=first;
    double total=0,worst=0;
    for(unsigned done=0;done<duration;){
        unsigned count=min(duration-done,BATCH);
        CHECK(QueryPerformanceCounter(&start));
        benchmarkTicks(count);
        CHECK(QueryPerformanceCounter(&end) && end.QuadPart>start.QuadPart);
        double ms=(end.QuadPart-start.QuadPart)*1000.0/freq.QuadPart;
        total+=ms;
        worst=fmax(worst,ms/count);
        done+=count;
        last=benchmarkCounts();
        peak.actors=max(peak.actors,last.actors);
        peak.combatants=max(peak.combatants,last.combatants);
        peak.shots=max(peak.shots,last.shots);
        peak.bodies=max(peak.bodies,last.bodies);
    }
    printf("Headless simulation, audio processing, no rendering. Counts: start / sampled peak / end\n");
    printf("BENCHMARK {\"warmup\":%d,\"batch\":%d,\"ticks\":%u,\"wall_ms\":%.6f,"
           "\"ms_per_tick\":%.9f,\"realtime_30hz\":%.6f,\"worst_batch_ms_per_tick\":%.9f,"
           "\"actors\":[%d,%d,%d],\"combatants\":[%d,%d,%d],\"shots\":[%d,%d,%d],"
           "\"bodies\":[%d,%d,%d],\"health\":%d,\"audio_disc\":%d,\"reverb\":%d,"
           "\"classic_squads\":%d,\"trace\":%d}\n",
           WARMUP,BATCH,duration,total,total/duration,duration*1000.0/(30*total),worst,
           first.actors,peak.actors,last.actors,first.combatants,peak.combatants,last.combatants,
           first.shots,peak.shots,last.shots,first.bodies,peak.bodies,last.bodies,
           D_800B2F10->health,!!speechFile,!!reverb.size,!!getenv("TPM_CLASSIC_SQUADS"),
            benchmarkTracing());
}
