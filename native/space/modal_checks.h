#ifndef NATIVE_SPACE_MODAL_CHECKS_H
#define NATIVE_SPACE_MODAL_CHECKS_H

/* Both peers are already connected. Run the move and menu loops in opposite
   orders so each gets tested as the sole remaining owner of the timer. */
static void spaceModalChecks(HWND hwnd){
    int host=sortie.role==SB_HOST,initial=sortie.match.tick;
    int reset=sortie.resetClock;
    SpaceInput neutral={0};
    SpaceInput *local=host?sortie.orders+sortie.seat:&sortie.net.peers[0].input;
    CHECK(sortie.testing && sortie.page==SB_FLIGHT && sortie.net.started);
    CHECK(!spaceModal.depth && !spaceModal.timer);
    if(!host)CHECK(local->buttons);
    sortie.resetClock=0;
    SendMessageA(hwnd,WM_KEYDOWN,VK_CONTROL,0);
    SendMessageA(hwnd,host?WM_ENTERSIZEMOVE:WM_ENTERMENULOOP,0,0);
    CHECK(spaceModal.depth==1 && spaceModal.timer && !sortie.clicks);
    SendMessageA(hwnd,host?WM_ENTERMENULOOP:WM_ENTERSIZEMOVE,0,0);
    CHECK(spaceModal.depth==2);
    SendMessageA(hwnd,host?WM_EXITMENULOOP:WM_EXITSIZEMOVE,0,0);
    CHECK(spaceModal.depth==1 && spaceModal.timer && !sortie.resetClock);

    /* Saturate the elapsed-time cap for exactly three 30 Hz steps, even
       if the test thread is preempted between the two messages. */
    spaceModal.before=GetTickCount()-SB_MODAL_MAX_MS;
    SendMessageA(hwnd,WM_TIMER,SB_MODAL_TIMER+1,0);
    CHECK(sortie.match.tick==initial && (host || local->buttons));
    SendMessageA(hwnd,WM_TIMER,SB_MODAL_TIMER,0);
    CHECK(sortie.net.started && sortie.match.humans==3 && sortie.page==SB_FLIGHT);
    CHECK(!memcmp(local,&neutral,sizeof neutral));
    CHECK(sortie.match.tick==initial+(host?3:0));
    SendMessageA(hwnd,host?WM_EXITSIZEMOVE:WM_EXITMENULOOP,0,0);
    CHECK(!spaceModal.depth && !spaceModal.timer && sortie.resetClock);
    CHECK(!KillTimer(hwnd,SB_MODAL_TIMER));
    /* KillTimer leaves already posted messages in the queue. */
    SendMessageA(hwnd,WM_TIMER,SB_MODAL_TIMER,0);
    CHECK(sortie.match.tick==initial+(host?3:0));
    CHECK(!spaceControlsNow(hwnd).buttons);
    sortie.resetClock=reset;
}
#endif
