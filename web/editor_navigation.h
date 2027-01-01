#ifndef WEB_EDITOR_NAVIGATION_H
#define WEB_EDITOR_NAVIGATION_H

static void cameraDraw(EditorSession *s,const EdItem *item){
    EditorCamera *c=&s->camera;
    int a[6];double rect[4];
    cameraRaster(c,a,rect);
    EM_ASM({
        self.tpmMap.frame=({event:"frame",token:$0,route:[],markers:[],
            view:[$1,$2,$3,$4,$5,$6],rect:[$7,$8,$9,$10],transform:[$11,$12,$13]});
    },s->generation,a[0],a[1],a[2],a[3],a[4],a[5],rect[0],rect[1],rect[2],rect[3],
      c->scale,cameraX(c,0),cameraY(c,0));
    for(int i=0;i<s->list.count;i++){
        const EditorObject *o=s->list.rows+i;
        if(!o->located)continue;
        double x=cameraX(c,o->x),y=cameraY(c,o->y);
        if(o->ref.type==ED_WAY)EM_ASM({self.tpmMap.frame.route.push([$0,$1]);},x,y);
        if(cameraMarker(c,o) && x>=-8 && x<=c->w+8 && y>=-8 && y<=c->h+8)
            EM_ASM({self.tpmMap.frame.markers.push([$0,$1,$2,$3]);},x,y,o->ref.type,o->ref.type==ED_PLAYER?6:4);
    }
    if(item->location){
        double x=cameraX(c,item->x)+(c->moving?c->dx:0),y=cameraY(c,item->y)+(c->moving?c->dy:0);
        EM_ASM({self.tpmMap.frame.selected=([$0,$1,$2,$3]);},x,y,
               s->doc->now.selected.type==ED_BLOCK?128*c->scale:0,item->radius*c->scale);
    }
    EM_ASM({self.tpmMap.send(self.tpmMap.frame);self.tpmMap.frame=null;});
}
static void cameraIntent(EditorSession *s,const char *op,int *a,int n){
    EM_ASM({
        self.tpmMap.send({event:"intent",token:$0,op:UTF8ToString($1),args:Array.from(HEAP32.subarray($2>>2,($2>>2)+$3))});
    },s->generation,op,a,n);
}
static void cameraScene(WebMap *m,EditorSession *s,int op,double x,double y,double z,double yaw,double pitch){
    EditorCamera *c=&s->camera;
    double k=op==3 || op>=6?c->ratio:1;
    int a[12]={op,cameraRound(c->w*c->ratio),cameraRound(c->h*c->ratio),c->type,c->through,c->grid,c->whole,
               cameraRound(x*k),cameraRound(y*k),cameraRound(z*k),cameraRound(yaw*k),cameraRound(pitch)};
    if(op>=7){cameraIntent(s,"scene",a,11);return;}
    char error[160]={0};
    if(editorView(&m->scene,&m->doc,&m->files,a,c->cut,error)<0)
        EM_ASM({self.tpmMap.send({event:"error",message:UTF8ToString($0),view:true});},error);
}
static void cameraDrop(EditorSession *s,const EdItem *item,double x,double y,int button){
    EditorCamera *c=&s->camera;
    if(hypot(c->dx,c->dy)>4){
        if(c->moving){
            int a[]={item->x+cameraRound(c->dx/c->scale),item->y-cameraRound(c->dy/c->scale),item->z,c->whole};
            cameraIntent(s,"move",a,4);
        }
    }else if(!button){
        if(s->placing==PLACE_GUN || c->type==ED_BLOCK){
            int a[]={cameraRound(c->x+(x-c->w*.5)/c->scale),cameraRound(c->y-(y-c->h*.5)/c->scale),c->cut};
            cameraIntent(s,s->placing==PLACE_GUN?"gun":"block",a,3);
        }else{
            int hit=cameraHit(c,&s->list,x,y);
            if(hit>=0){
                EdRef ref=s->list.rows[hit].ref;
                int a[]={ref.type,ref.id,ref.point};
                cameraIntent(s,"select",a,3);
            }
        }
    }
}
static void navigate(WebMap *m,EditorSession *s,const double *raw){
    EditorCamera *c=&s->camera;
    int op=raw[0],flying=s->input.keys;
    char key[96]="";
    if((op==NAV_KEY || op==NAV_RELEASE) && !actionQuery(key,sizeof key))return;
    EditorEffect effect=editorInput(&s->input,c,s->placing,op,raw+9,key);
    if(!!flying!=!!s->input.keys)
        EM_ASM({self.tpmMap.send({event:"flight",token:$0,on:$1});},s->generation,!!s->input.keys);
    const double *a=effect.a;
    if(effect.kind==INPUT_IDLE)return;
    if(effect.kind==INPUT_BUTTON){
        if(!strcmp(effect.button,"lower") || !strcmp(effect.button,"higher")){
            EdItem selected={0};
            edItem(s->doc,s->doc->now.selected,&selected);
            int z=c->cut==100000?selected.z+256:c->cut;
            c->cut=fmin(65536,fmax(-65536,z+(effect.button[0]=='l'?-256:256)));
            EM_ASM({self.tpmMap.send({event:"cut",token:$0,z:$1,enable:true});},s->generation,c->cut);
            return;
        }
        if(!strcmp(effect.button,"escape"))s->placing=PLACE_NONE;
        EM_ASM({self.tpmMap.send({event:"button",token:$0,name:UTF8ToString($1)});},s->generation,effect.button);
        return;
    }
    if(effect.kind==INPUT_PICK){
        EM_ASM({self.tpmMap.send({event:"pick",token:$0,x:$1,y:$2});},s->generation,(int)a[0],(int)a[1]);
        return;
    }
    EdItem item={0};
    if(!edItem(s->doc,s->doc->now.selected,&item))item=(EdItem){0};
    if(c->scene)EM_ASM({self.tpmMap.send({event:"viewport",token:$0,w:$1,h:$2});},
                       s->generation,1440/c->ratio,1024/c->ratio);
    switch(effect.kind){
    case INPUT_DRAW:if(!s->input.active)c->moving=0;break;
    case INPUT_FOCUS:
        if(!item.location)return;
        c->x=item.x;c->y=item.y;
        if(c->scene){cameraScene(m,s,1,0,0,0,0,0);return;}
        if(c->cut!=100000){
            c->cut=item.z+128;
            EM_ASM({self.tpmMap.send({event:"cut",token:$0,z:$1});},s->generation,c->cut);
        }
        break;
    case INPUT_ZOOM:{
        double by=a[0];
        if(by<=0)return;
        if(c->scene){cameraScene(m,s,4,100*log(by)/log(1/.85),0,0,0,0);return;}
        cameraZoom(c,by,a[3]?a[1]:c->w*.5,a[3]?a[2]:c->h*.5);break;
    }
    case INPUT_PAN:
        cameraPan(c,c->x+a[0]*80/c->scale,c->y+a[1]*80/c->scale);break;
    case INPUT_FLIGHT:{
        double speed=cameraSpeed(a[0],a[1]!=0),turn=fmax(0,fmin(a[0],80))*.26;
        cameraScene(m,s,5,speed*a[2],speed*a[3],speed*a[4],turn*a[5],turn*a[6]);return;
    }
    case INPUT_START:
        c->startX=c->x;c->startY=c->y;c->dx=c->dy=0;
        c->moving=s->placing!=PLACE_GUN && !a[2] && item.movable && c->type!=ED_BLOCK &&
                  hypot(a[0]-cameraX(c,item.x),a[1]-cameraY(c,item.y))<=12;
        return;
    case INPUT_DRAG:
        c->dx=a[0];c->dy=a[1];
        if(!c->moving)cameraPan(c,c->startX-c->dx/c->scale,c->startY+c->dy/c->scale);
        break;
    case INPUT_DROP:
        cameraDrop(s,&item,a[0],a[1],a[2]);c->moving=0;break;
    case INPUT_SCENE:
        cameraScene(m,s,a[0],a[1],a[2],a[3],a[4],a[5]);
        return;
    default:return;
    }
    if(c->scene)cameraScene(m,s,0,0,0,0,0,0);
    else cameraDraw(s,&item);
}
#endif
