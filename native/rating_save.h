// Optional companion. A version 1/2 replay still stands alone. Bind the
// scores to that exact slot, not just the level or inventory at its start.
typedef struct {
    unsigned version,tag,replay;
    CampaignRating history;
    unsigned check;
} RatingFile;
_Static_assert(sizeof(RatingFile)==124,"Windows rating file layout");
enum { RATING_VERSION=0x52540001 };
static int ratingSaveMissed;
static void ratingPath(WCHAR *path){
    wcscpy(path,savePath);
    wcscat(path,L".rating");
}
static unsigned ratingChecksum(const RatingFile *record){
    return fingerprint((const u8*)record,offsetof(RatingFile,check));
}
static int readRatingFile(RatingFile *record){
    WCHAR path[MAX_PATH];
    ratingPath(path);
    FILE *f=_wfopen(path,L"rb");
    if(!f)return errno==ENOENT?0:-1;
    int ok=fread(record,sizeof *record,1,f)==1 && fgetc(f)==EOF &&
           record->version==RATING_VERSION && record->tag && record->tag<=255 &&
           record->check==ratingChecksum(record);
    if(ferror(f))ok=-1;
    fclose(f);
    return ok;
}
static CampaignRating loadRating(const SaveHeader *h,const InputFrame *data,unsigned replay){
    RatingFile record;
    if(h->version==0x504d0002 && data->pad && readRatingFile(&record)==1 &&
       record.tag==data->pad && record.replay==replay && validRating(&record.history,h->level) &&
       (h->initial.level || record.history.first==h->level))
        return record.history;
    return startRating(h->level,0);
}
// A separate tag in the first frame's unused byte also distinguishes
// identical one-tick replays after a restart, if the second rename fails.
static u8 nextRatingTag(void){
    RatingFile old;
    int status=readRatingFile(&old);
    // A locked file might hold any valid tag. Save the game without one.
    if(status<0)return 0;
    return status?old.tag%255+1:1;
}
static int writeRatingFile(unsigned replay){
    if(!inputs[0].pad)return 0;
    RatingFile record={RATING_VERSION,inputs[0].pad,replay,rating};
    record.check=ratingChecksum(&record);
    WCHAR path[MAX_PATH],temp[MAX_PATH];
    ratingPath(path);
    wcscpy(temp,path);wcscat(temp,L".tmp");
    FILE *f=_wfsopen(temp,L"wb",_SH_DENYRW);
    if(!f)return 0;
    int ok=fwrite(&record,sizeof record,1,f)==1;
    return !fclose(f) && ok && MoveFileExW(temp,path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
}
