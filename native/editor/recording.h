#ifndef ED_RECORDING_H
#define ED_RECORDING_H

/* The standalone editor has no mixer or game tick. Keep the header at a
   stable address until Windows releases it, even if the dialog closes. */
static HWAVEOUT edOutput;
static WAVEHDR edBuffer;

int editorRecordingStop(void){
    if(edOutput){
        if((edBuffer.dwFlags&WHDR_INQUEUE) && waveOutReset(edOutput))return 0;
        if((edBuffer.dwFlags&WHDR_PREPARED) &&
           waveOutUnprepareHeader(edOutput,&edBuffer,sizeof edBuffer))return 0;
        if(waveOutClose(edOutput))return 0;
        edOutput=NULL;
    }
    free(edBuffer.lpData);
    edBuffer=(WAVEHDR){0};
    return 1;
}

int editorRecordingDone(void){
    return !edBuffer.lpData || (edBuffer.dwFlags&WHDR_DONE);
}

static const char *edReadRecording(int speech){
    const char *missing="This line has no playable recording.";
    if((unsigned)speech>=sizeof speechEntries/sizeof *speechEntries)return missing;
    u8 entry[8];
    FILE *exe=fopen("disc/SLES_020.34","rb");
    if(!exe)return "Cannot open the EU disc's recording index (SLES_020.34).";
    int ok=!fseek(exe,0x627d4L+speech*8,SEEK_SET) && fread(entry,1,8,exe)==8;
    fclose(exe);
    if(!ok)return "Cannot read the recording index (SLES_020.34).";
    for(int i=0;i<3;i++)if((entry[i]&15)>9 || entry[i]>0x99)return missing;
    int seconds=bankBcd(entry[1]),frames=bankBcd(entry[2]);
    int sector=(bankBcd(entry[0])*60+seconds)*75+frames-150;
    unsigned bytes=word(entry+4);
    if(seconds>=60 || frames>=75 || sector<0 || !bytes || bytes%16 || bytes>16000000)return missing;

    /* discRead bounds the entire request to FILE.001. Never replace a game handle. */
    if(discImage)return "The disc is already in use.";
    u8 *raw=malloc(bytes);
    if(!raw)return "Not enough memory to preview this recording.";
    discImage=fopen(ED_DISC_IMAGE,"rb");
    ok=discImage && discRead(1,sector*2048,raw,bytes);
    if(discImage)fclose(discImage);
    discImage=NULL;
    Clip clip=ok?decodeClip(raw,bytes,1):(Clip){0};
    free(raw);
    if(!ok)return "Cannot read this recording. Check the EU disc image in the disc folder.";
    if(!clip.data)return "Not enough memory to preview this recording.";
    int i=0;
    while(i<clip.frames && !clip.data[i])i++;
    if(i==clip.frames){free(clip.data);return "This recording is silent.";}
    edBuffer.lpData=(char *)clip.data;
    edBuffer.dwBufferLength=clip.frames*sizeof *clip.data;
    return NULL;
}

const char *editorRecordingPlay(int speech,int offline){
    if(!editorRecordingStop())return "Windows could not stop the previous recording. Try again.";
    const char *error=edReadRecording(speech);
    if(error || offline)return error;
    WAVEFORMATEX fmt={WAVE_FORMAT_PCM,1,22050,44100,2,16,0};
    HWAVEOUT out=NULL;
    if(!waveOutOpen(&out,WAVE_MAPPER,&fmt,0,0,CALLBACK_NULL)){
        edOutput=out;
        if(!waveOutPrepareHeader(out,&edBuffer,sizeof edBuffer) &&
           !waveOutWrite(out,&edBuffer,sizeof edBuffer))return NULL;
    }
    editorRecordingStop();
    return "Cannot play this recording. Check your Windows sound output and try again.";
}
#endif
