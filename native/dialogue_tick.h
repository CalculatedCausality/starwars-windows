#ifndef NATIVE_DIALOGUE_TICK_H
#define NATIVE_DIALOGUE_TICK_H

/* The input edges belong to the physical controls, even while the player
   is prevented from walking. D_80086814 is cleared during a question, so
   using that as last frame's Use button would confirm a held key twice. */
static int dialogueTick(int actions,int buttons,int delta){
    static int lastButtons,lastUse;
    Talk *t=&D_800B84F4;
    int use=actions&ACTION_USE;
    D_8008635C=buttons&~lastButtons;
    D_80086364=use&~lastUse;
    lastButtons=buttons;lastUse=use;
    if(!t->on)return 0;
    int locked=t->asks;
    if(!locked)D_8008635C&=BUTTON_CROSS;
    if(!replayEffect(COMBO_DIALOG)){
        // Before separate Use and Cross, both were recorded as Cross.
        D_80086364=0;
        if(locked){
            claimDialogInput(1);
            if(areDialogAnswersReady())t->answersNow=1;
        }
        if(locked?t->end<D_8009A9A0->time:!isDialogLineActive())endDialog(0);
        else if(t->wait>0)t->wait--;
        else updateDialogSelection(delta);
        return locked;
    }
    // handleDialogMessage: selection, then the state changes at the top
    // of drawDialogOverlay. Replays and skipped frames must do both once.
    updateDialogSelection(delta);
    if(locked)claimDialogInput(1);
    if(locked?t->end<D_8009A9A0->time:!isDialogLineActive())endDialog(0);
    else if(t->chosen>=0 && t->time>=2868)t->wait=2;
    else if(t->wait>0)t->wait--;
    else if(areDialogAnswersReady())t->answersNow=1;
    return locked;
}

#endif
