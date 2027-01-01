#pragma once

enum { CAPTION_LEFT=8, CAPTION_RIGHT=312, CAPTION_BOTTOM=209, CAPTION_STEP=12 };

static int captionTop(int lines){return CAPTION_BOTTOM-CAPTION_STEP*lines;}

// Rows remaining at each reply's first line, including authored line breaks.
static void replyRows(const Talk *t,int rows[ANSWERS+1]){
    rows[t->count]=0;
    for(int i=t->count-1;i>=0;i--)
        rows[i]=rows[i+1]+*TALK_TEXT(t->answers[i].text);
}
