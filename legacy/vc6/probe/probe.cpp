#include <stdio.h>
#include "Proto_mch.h"
#define CHECK(x) do { printf("calling %s\n",#x); int rc=(x); printf("%s = %d\n",#x,rc); if(rc<0) return 1; } while(0)
int main(int argc,char **argv){
 SetErrorMode(SEM_NOGPFAULTERRORBOX);
 setbuf(stdout,NULL);
 char path[MAX_PATH];
 GetModuleFileNameA(GetModuleHandleA("mchms.dll"),path,sizeof(path));
 printf("DLL %s\n",path);
 if(argc==2){
  int h=Init_Module_MCH(SIMULATE,0);
  printf("single handle=%d\n",h);
  if(h<0)return 2;
  usint word=0;
  CHECK(Command_Word_MCH(1,TRANSMIT,1,10,&word));
  printf("command=%04x\n",word);
  if(!strcmp(argv[1],"bc")) CHECK(Set_Mode_MCH(h,BC_MODE_MCH));
  if(!strcmp(argv[1],"rt")) CHECK(Set_Mode_MCH(h,RT_MODE_MCH));
  CHECK(Release_Module_MCH(h));
  return 0;
 }
 int b=Init_Module_MCH(SIMULATE,0),r=Init_Module_MCH(SIMULATE,1);
 printf("BC=%d RT=%d\n",b,r);
 if(b<0 || r<0 || b==r)return 2;
 CHECK(Set_Mode_MCH(b,BC_MODE_MCH));
 CHECK(Set_Protocol_MCH(b,MIL_STD_1553B));
 CHECK(Set_Mode_MCH(r,RT_MODE_MCH));
 CHECK(Set_Protocol_MCH(r,MIL_STD_1553B));
 CHECK(Set_RT_Num_MCH(r,1));
 usint tx[32]={0x1234,0x5678},rx[40]={0},seed[32]={0xaaaa,0xbbbb};
 CHECK(Load_Datablk_MCH(r,1,0,tx));
 CHECK(Read_Datablk_MCH(r,1,0,rx,STANDARD_CMD,TRANSMIT));
 printf("RT read %04x %04x %04x %04x\n",rx[0],rx[1],rx[2],rx[3]);
 CMDENTRY cmd={0},loop={0},out={0};
 cmd.control=SENDMSG|CW_BUS_A;
 CHECK(Command_Word_MCH(1,TRANSMIT,1,10,&cmd.command1));
 CHECK(Set_BC_Cmd_MCH(b,0,&cmd));
 loop.control=GOTO_MSG;
 CHECK(Set_BC_Cmd_MCH(b,1,&loop));
 CHECK(Get_BC_Cmd_MCH(b,0,&out));
 printf("command=%04x control=%04x\n",out.command1,out.control);
 CHECK(Load_BC_Datablk_MCH(b,0,10,seed));
 CHECK(Read_BC_Datablk_MCH(b,0,10,rx));
 printf("BC read %04x %04x\n",rx[0],rx[1]);
 CHECK(Run_RT_MCH(r));
 CHECK(Run_BC_MCH(b));
 DWORD start=GetTickCount();
 int changed=0;
 for(int i=1;i<=100;i++){
  if(i==51){
   tx[0]=0x4321;
   CHECK(Load_Datablk_MCH(r,1,0,tx));
   CHECK(Read_Datablk_MCH(r,1,0,rx,STANDARD_CMD,TRANSMIT));
   printf("RT updated %04x %04x %04x %04x\n",rx[0],rx[1],rx[2],rx[3]);
  }
  Sleep(50);
  if(Read_BC_Datablk_MCH(b,0,10,rx)<0)return 3;
  if(memcmp(rx,seed,20))changed++;
  if(i%25==0){
   usint last=0xffff,access=0xffff;
   CHECK(Last_BC_Cmdnum_MCH(b,&last));
   CHECK(Get_Datablk_Accessed_MCH(r,1,TRANSMIT,STANDARD_CMD,&access));
   CHECK(Get_BC_Cmd_MCH(b,0,&out));
   printf("%lu ms BC=%04x %04x last=%04x accessed=%04x status=%04x\n",GetTickCount()-start,rx[0],rx[1],last,access,out.status1);
  }
 }
 printf("changed samples %d/100\n",changed);
 CHECK(Stop_Card_MCH(b));
 CHECK(Stop_Card_MCH(r));
 CHECK(Release_Module_MCH(r));
 CHECK(Release_Module_MCH(b));
 return 0;
}
