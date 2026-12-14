#include <stdio.h>
#include <math.h>
#include "../fw/tqb.h"
int main(){ const char*N[]={"DRUMS","BASS","DRONE","PADS","PULSE","COMMS"};
 for(int l=0;l<6;l++){ fw_init(48000); for(int k=0;k<L_N;k++) if(k!=l) T.lvl[k]=0; T.space=0; T.armed=1;
  float L[256],R[256]; double s2=0,pk=0; int n=0;
  for(int b=0;b<48000*16/256;b++){ fw_audio(L,R,256); if(b>48000*2/256) for(int i=0;i<256;i++){s2+=L[i]*L[i]; if(fabsf(L[i])>pk)pk=fabsf(L[i]); n++;}}
  printf("%-6s rms %.3f peak %.3f\n",N[l],sqrt(s2/n),pk);}
 fw_init(48000); for(int k=0;k<L_N;k++) T.lvl[k]=0; T.space=1; T.lvl[L_PADS]=.55; {float L[256],R[256]; double s2=0; int n=0; for(int b=0;b<48000*16/256;b++){fw_audio(L,R,256); if(b>400) for(int i=0;i<256;i++){s2+=L[i]*L[i];n++;}} printf("PADS+REV rms %.3f\n",sqrt(s2/n));}
}
