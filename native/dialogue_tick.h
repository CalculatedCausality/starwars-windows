#ifndef NATIVE_DIALOGUE_TICK_H
#define NATIVE_DIALOGUE_TICK_H

static Talk *const currentTalk = &D_800B84F4;
static s32 *const dialogInputOwner = &D_8007774C;
static int dialogClock(void){return D_8009A9A0->time;}
static int dialogSpeechEnabled(void){return D_80077B34.speechOn;}
static int dialogSubtitlesEnabled(void){return D_80077B34.subtitles;}
static int dialogLineCount(int text){return *TALK_TEXT(text);}
#include "clones/dialogue_answers.h"

/* Track physical controls even while walking is blocked. The player's
   actions are cleared during a question, which would repeat a held Use. */
static int lastDialogButtons,lastDialogUse;
static int dialogueTick(int actions,int buttons,int delta){
    Talk *t=currentTalk;
    int use=actions&ACTION_USE;
    int buttonEdges=buttons&~lastDialogButtons;
    int actionEdges=use&~lastDialogUse;
    lastDialogButtons=buttons;lastDialogUse=use;
    if(!t->on)return 0;
    int locked=t->asks;
    if(!locked)buttonEdges&=BUTTON_CROSS;
    if(!replayEffect(COMBO_DIALOG)){
        // Before separate Use and Cross, both were recorded as Cross.
        if(locked){
            claimDialogInput(1);
            if(areDialogAnswersReady())t->answersNow=1;
        }
        if(locked?t->end<dialogClock():!isDialogLineActive())endDialog(0);
        else if(t->wait>0)t->wait--;
        else updateDialogSelection(delta,0,buttonEdges);
        return locked;
    }
    // handleDialogMessage: selection, then the state changes at the top
    // of drawDialogOverlay. Replays and skipped frames must do both once.
    updateDialogSelection(delta,actionEdges,buttonEdges);
    if(locked)claimDialogInput(1);
    if(locked?t->end<dialogClock():!isDialogLineActive())endDialog(0);
    else if(t->chosen>=0 && t->time>=2868)t->wait=2;
    else if(t->wait>0)t->wait--;
    else if(areDialogAnswersReady())t->answersNow=1;
    return locked;
}

#endif
