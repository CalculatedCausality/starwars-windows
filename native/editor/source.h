#ifndef ED_SOURCE_H
#define ED_SOURCE_H

/* Original level, art and donor records use the game's asset root. Keep
   writable copies, their receipts and mission scripts in their own storage. */
static uint8_t *edReadSource(const char *path,size_t limit,size_t *size,char error[160]){
    uint8_t *bytes=gameResource(path,limit,size);
    if(!bytes)edFail(error,"Could not read %s.",path);
    return bytes;
}

#endif
