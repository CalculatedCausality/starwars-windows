#pragma once
#include "caption_rows.h"

// Store only a pending gesture. The simulation and the save see normal buttons.
static struct {void *speaker;int prompt,count,target,click;} replyMouse;
static void cancelReply(void){replyMouse.count=0;}

static int replyReady(const Talk *t){
    return t->on && t->asks && t->answersNow && !t->wait && t->chosen<0 && t->count>0;
}

static int replyAt(const Talk *t,int x,int y,int w,int h,int scene){
    if(!replyReady(t) || w<=0 || h<=0)return -1;
    WorldFrame f=worldFrame(w,h,scene);
    // GL measures the viewport from the bottom. Test client pixel centres
    // against the same 320x240 overlay (rows 30..209 for letterboxed scenes).
    x-=f.x;y-=h-f.y-f.h;
    if(x<0 || y<0 || x>=f.w || y>=f.h)return -1;
    double u=(x+.5)*320/f.w,v=(y+.5)*(scene?180:240)/f.h+(scene?30:0);
    if(u<CAPTION_LEFT || u>=CAPTION_RIGHT)return -1;
    int rows[ANSWERS+1];
    replyRows(t,rows);
    for(int i=0;i<t->count;i++)
        if(v>=captionTop(rows[i]) && v<captionTop(rows[i+1]))return i;
    return -1;
}

static void pointReply(const Talk *t,int target,int click){
    if(replyMouse.count && replyMouse.click)return; // motion after pressing cannot redirect it
    if(target<0){cancelReply();return;}
    replyMouse.speaker=t->with;
    replyMouse.prompt=t->text;
    replyMouse.count=t->count;
    replyMouse.target=target;
    replyMouse.click=click;
}

static void replyButtons(int live,int *actions,int *buttons){
    const Talk *t=currentTalk;
    if(!replyMouse.count)return;
    if(!live || !replyReady(t) || t->with!=replyMouse.speaker || t->text!=replyMouse.prompt ||
       t->count!=replyMouse.count){
        cancelReply();
        return;
    }
    // Hover yields to physical input. A click owns even the release ticks
    // between recorded steps, so Enter cannot accept an intermediate row.
    int controls=BUTTON_UP|BUTTON_DOWN|BUTTON_CROSS;
    if(replyMouse.click){
        *buttons&=~controls;
        *actions&=~ACTION_USE;
    }else if((*buttons&controls) || (*actions&ACTION_USE&~lastDialogUse)){
        cancelReply();
        return;
    }
    int down=(replyMouse.target-t->at+t->count)%t->count;
    if(down){
        int step=down<=t->count/2?BUTTON_DOWN:BUTTON_UP;
        if(lastDialogButtons&step)return; // release before a repeated edge
        *buttons|=step;
        if(down!=1 && down!=t->count-1)return;
    }
    if(replyMouse.click){
        if((lastDialogButtons&BUTTON_CROSS) || t->down)return;
        *buttons|=BUTTON_CROSS;
    }
    cancelReply();
}
