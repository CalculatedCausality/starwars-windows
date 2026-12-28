// Keep the credits' disc logo and palette. The time is the winning attempt
// in each level, measured in game seconds, excluding menus and movies.
static int ratingInput(UINT msg,WPARAM key,LPARAM l){
    if((msg==WM_KEYDOWN && !(l&(1L<<30)) && (key==VK_RETURN || key==VK_ESCAPE)) ||
       msg==WM_LBUTTONDOWN || msg==WM_RBUTTONDOWN){
        endingRating=(CampaignRating){0};
        menuShow(ROOT_MENU);
    }
    return msg==WM_KEYDOWN || msg==WM_LBUTTONDOWN || msg==WM_RBUTTONDOWN || msg==WM_MOUSEMOVE;
}
static void ratingText(HDC dc,int x,int y,int align,const WCHAR *s){
    SetTextAlign(dc,TA_TOP|align);
    TextOutW(dc,x,y,s,lstrlenW(s));
}
static void ratingTime(HDC dc,int y,unsigned seconds){
    WCHAR text[24];
    swprintf(text,24,L"%u:%02u:%02u",seconds/3600,seconds/60%60,seconds%60);
    ratingText(dc,991,y,TA_RIGHT,text);
}
static void drawRating(HDC dc,u32 *pixels,const u16 art[240][320]){
    drawCreditsBackdrop(dc,pixels,art);
    HFONT normal=CreateFontW(-26,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,L"Segoe UI");
    HFONT bold=CreateFontW(-26,0,0,0,FW_SEMIBOLD,0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,L"Segoe UI");
    HFONT title=CreateFontW(-38,0,0,0,FW_BOLD,0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,L"Georgia");
    HGDIOBJ old=SelectObject(dc,title);
    int rank=finalRating(&endingRating);
    WCHAR label[64],name[64],heading[132];
    if(rank>=0 && discLabel(TEXT_RATING,label) && discLabel(TEXT_RATINGS+rank,name))
        swprintf(heading,132,L"%ls: %ls",label,name);
    else wcscpy(heading,L"Mission times");
    SetTextColor(dc,RGB(255,220,108));
    ratingText(dc,640,126,TA_CENTER,heading);
    SelectObject(dc,bold);
    SetTextColor(dc,RGB(155,204,228));
    ratingText(dc,289,187,TA_LEFT,L"Mission");
    if(rank>=0)ratingText(dc,776,187,TA_CENTER,L"Skill");
    ratingText(dc,991,187,TA_RIGHT,L"Time");
    SelectObject(dc,normal);
    unsigned total=0;
    for(unsigned i=0;i<campaignCount;i++){
        int y=226+i*31;
        int known=i>=endingRating.first;
        SetTextColor(dc,known?RGB(222,235,248):RGB(144,164,183));
        if(!discLabel(TEXT_LEVELS+i,name))
            MultiByteToWideChar(CP_ACP,0,levelNames[i],-1,name,64);
        ratingText(dc,289,y,TA_LEFT,name);
        if(!known){
            ratingText(dc,991,y,TA_RIGHT,L"\x2014");
            continue;
        }
        if(rank>=0){
            WCHAR number[]={(WCHAR)(L'0'+endingRating.skills[i]),0};
            ratingText(dc,776,y,TA_CENTER,number);
        }
        total+=endingRating.seconds[i];
        ratingTime(dc,y,endingRating.seconds[i]);
    }
    SelectObject(dc,bold);
    SetTextColor(dc,RGB(255,220,108));
    ratingText(dc,289,589,TA_LEFT,rank<0?L"Recorded time":L"Total time");
    ratingTime(dc,589,total);
    SelectObject(dc,normal);
    SetTextColor(dc,RGB(155,204,228));
    if(rank<0)ratingText(dc,640,632,TA_CENTER,L"A rating needs a complete campaign record.");
    ratingText(dc,640,671,TA_CENTER,L"Click or press Enter for the main menu");
    SelectObject(dc,old);
    DeleteObject(normal);DeleteObject(bold);DeleteObject(title);
}
