#ifndef ED_PICTURES_H
#define ED_PICTURES_H

static int edPictureFailed;

static int edPictureOwned(HWND h){
    DWORD pid=0;
    return h && GetWindowThreadProcessId(h,&pid) && pid==GetCurrentProcessId();
}

/* Both the DIB and GL start at the bottom left. Pack directly into the
   child client rectangle, preserving the DIB's DWORD-aligned row stride. */
static int edPictureGL(HWND parent,HWND child,int w,int h,void *bits){
    RECT r;
    POINT p={0,0};
    GLint buffer;
    if(!edPictureOwned(child) || !IsChild(parent,child) || !wglGetCurrentContext() ||
       WindowFromDC(wglGetCurrentDC())!=child || !GetClientRect(child,&r) ||
       !ClientToScreen(child,&p) || !ScreenToClient(parent,&p) ||
       r.right<=0 || r.bottom<=0 || p.x<0 || p.y<0 ||
       p.x>w-r.right || p.y>h-r.bottom || glGetError()!=GL_NO_ERROR)return 0;
    glGetIntegerv(GL_READ_BUFFER,&buffer);
    glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);
    if(glGetError()!=GL_NO_ERROR)return 0;
    glReadBuffer(GL_BACK);
    glPixelStorei(GL_PACK_ALIGNMENT,4);
    glPixelStorei(GL_PACK_ROW_LENGTH,w);
    glPixelStorei(GL_PACK_SKIP_PIXELS,p.x);
    glPixelStorei(GL_PACK_SKIP_ROWS,h-p.y-r.bottom);
    glReadPixels(0,0,r.right,r.bottom,GL_BGR_EXT,GL_UNSIGNED_BYTE,bits);
    glPopClientAttrib();
    glReadBuffer(buffer);
    return glGetError()==GL_NO_ERROR;
}

/* Hidden windows can print an empty single-line edit or just the combo
   frame and arrow. Use the control's own value, font and formatting rect. */
static int edPictureField(HWND child,HDC dc,RECT box,int combo){
    RECT text={0};
    WCHAR value[512];
    HFONT font=(HFONT)SendMessageW(child,WM_GETFONT,0,0);
    int enabled=IsWindowEnabled(child),len=0;
    if(combo){
        COMBOBOXINFO info={0};
        info.cbSize=sizeof info;
        if(!GetComboBoxInfo(child,&info))return 0;
        box=text=info.rcItem;
        text.left+=2;
        LRESULT item=SendMessageW(child,CB_GETCURSEL,0,0);
        if(item!=CB_ERR){
            LRESULT size=SendMessageW(child,CB_GETLBTEXTLEN,item,0);
            if(size<0 || size>=512)return 0;
            len=(int)SendMessageW(child,CB_GETLBTEXT,item,(LPARAM)value);
            if(len==CB_ERR)return 0;
        }
    }else{
        if(!DrawEdge(dc,&box,EDGE_SUNKEN,BF_RECT|BF_ADJUST))return 0;
        SendMessageW(child,EM_GETRECT,0,(LPARAM)&text);
        OffsetRect(&text,box.left,box.top);
        len=GetWindowTextW(child,value,512);
    }
    if(!FillRect(dc,&box,GetSysColorBrush(enabled?COLOR_WINDOW:COLOR_BTNFACE)))return 0;
    if(font)SelectObject(dc,font);
    SetBkMode(dc,TRANSPARENT);
    SetTextColor(dc,GetSysColor(enabled?COLOR_WINDOWTEXT:COLOR_GRAYTEXT));
    return !len || DrawTextW(dc,value,len,&text,DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX);
}

/* The bitmap starts at the parent client origin. WM_PRINT with PRF_CHILDREN
   instead positions controls relative to the outer frame. Paint back to
   front, including each control's own borders, but never the desktop. */
static int edPictureControls(HWND parent,HWND canvas,HDC dc,const RECT *client){
    if(!FillRect(dc,client,GetSysColorBrush(COLOR_BTNFACE)))return 0;
    HWND first=GetWindow(parent,GW_CHILD);
    for(HWND child=first?GetWindow(first,GW_HWNDLAST):NULL;child;child=GetWindow(child,GW_HWNDPREV)){
        RECT r;
        WCHAR cls[64];
        if(child==canvas || !(GetWindowLongW(child,GWL_STYLE)&WS_VISIBLE))continue;
        if(!edPictureOwned(child) || !GetWindowRect(child,&r) ||
           !GetClassNameW(child,cls,64))return 0;
        MapWindowPoints(NULL,parent,(POINT *)&r,2);
        int saved=SaveDC(dc);
        if(!saved || !SetViewportOrgEx(dc,r.left,r.top,NULL))return 0;
        OffsetRect(&r,-r.left,-r.top);
        if(IntersectClipRect(dc,0,0,r.right,r.bottom)==ERROR)return 0;
        int edit=!lstrcmpiW(cls,L"Edit") && !(GetWindowLongW(child,GWL_STYLE)&ES_MULTILINE);
        int combo=!lstrcmpiW(cls,L"ComboBox");
        if(!edit){
            int state=SaveDC(dc);
            if(!state)return 0;
            SendMessageW(child,WM_PRINT,(WPARAM)dc,PRF_NONCLIENT|PRF_CLIENT|PRF_ERASEBKGND);
            if(!RestoreDC(dc,state))return 0;
        }
        if((edit || combo) && !edPictureField(child,dc,r,combo))return 0;
        if(!RestoreDC(dc,saved))return 0;
    }
    return 1;
}

/* --test-editor only. Call after drawing and before SwapBuffers. */
static int edPicture(HWND parent,HWND glChild,const char *name){
    char path[96];
    RECT r;
    BITMAPINFO info={0};
    BITMAPINFOHEADER *b=&info.bmiHeader;
    BITMAPFILEHEADER file={0};
    HDC dc=NULL;
    HBITMAP dib=NULL;
    HGDIOBJ old=NULL;
    void *bits=NULL;
    FILE *out;
    int w,h,n,ok=0;
    if(!name || !*name || !edPictureOwned(parent) || !GetClientRect(parent,&r))goto done;
    for(const char *s=name;*s;s++)
        if(!((*s>='a' && *s<='z') || (*s>='A' && *s<='Z') ||
             (*s>='0' && *s<='9') || *s=='-' || *s=='_'))goto done;
    n=snprintf(path,sizeof path,"native/build/editor-%s.bmp",name);
    if(n<0 || n>=(int)sizeof path)goto done;
    w=r.right;h=r.bottom;
    if(w<=0 || h<=0 || w>16384 || h>16384)goto done;
    b->biSize=sizeof *b;b->biWidth=w;b->biHeight=h;b->biPlanes=1;b->biBitCount=24;
    b->biSizeImage=((3*w+3)&~3)*h;
    file.bfType=0x4d42;file.bfOffBits=sizeof file+sizeof *b;
    file.bfSize=file.bfOffBits+b->biSizeImage;
    dc=CreateCompatibleDC(NULL);
    if(!dc)goto done;
    dib=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,NULL,0);
    if(!dib || !(old=SelectObject(dc,dib)))goto done;
    if(!edPictureControls(parent,glChild,dc,&r))goto done;
    if(!GdiFlush() || (glChild && !edPictureGL(parent,glChild,w,h,bits)))goto done;
    out=fopen(path,"wb");
    if(!out)goto done;
    ok=fwrite(&file,sizeof file,1,out)==1 && fwrite(b,sizeof *b,1,out)==1 &&
       fwrite(bits,1,b->biSizeImage,out)==b->biSizeImage;
    if(fclose(out))ok=0;
done:
    if(old)SelectObject(dc,old);
    if(dib)DeleteObject(dib);
    if(dc)DeleteDC(dc);
    if(!ok)edPictureFailed=1;
    return ok;
}

void editorDialogPicture(HWND dialog,const char *name){
    edPicture(dialog,NULL,name);
}

#endif
