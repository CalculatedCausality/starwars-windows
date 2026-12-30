#ifndef NATIVE_MISSION_LOG_H
#define NATIVE_MISSION_LOG_H
#include <stddef.h>
#include <string.h>

/* Keep the author's line breaks in the two panels of the paused log. */
typedef struct {char title[32],body[6][34],detail[2][34];} MissionLog;
static int parseMissionLog(MissionLog *entry,const char *text,size_t length){
    *entry=(MissionLog){0};
    for(int i=0;i<9;i++){
        char *target=!i?entry->title:i<7?entry->body[i-1]:entry->detail[i-7];
        const char *sep=memchr(text,'|',length);
        size_t n=sep?(size_t)(sep-text):length;
        if((!n && i<2) || n>=(i?sizeof entry->body[0]:sizeof entry->title) ||
           (i<8)!=(sep!=NULL))return 0;
        for(size_t j=0;j<n;j++)if((unsigned char)text[j]<32 || (unsigned char)text[j]>126)return 0;
        memcpy(target,text,n);
        if(!sep)break;
        text+=n+1;length-=n+1;
    }
    return 1;
}
#endif
