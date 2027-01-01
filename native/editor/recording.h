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
    if((unsigned)speech>=SPEECH_COUNT)return "This line has no playable recording.";
    if(speechFile)return "The game is already using the audio files.";
    FILE *fp=fopen(audioSourcePath(),"rb");
    Clip clip=readStream(fp,speech,0);
    if(fp)fclose(fp);
    if(!clip.data)return "Cannot read this recording. Check the game's audio files.";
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
