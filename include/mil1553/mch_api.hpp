#pragma once

// Compatibility header for the subset of the Excalibur PCI/MCH software API
// used by this project. On the lab machine the real build can define
// MIL1553_USE_VENDOR_MCH and put the vendor SDK header directory on the include
// path; the source code then calls the vendor DLL through the same names.

#include <cstdint>

#if defined(MIL1553_USE_VENDOR_MCH)
#include "proto_mch.h"
#else

using usint = unsigned short;

struct CMDENTRY {
    unsigned short control;
    unsigned short command1;
    unsigned short command2;
    unsigned short status1;
    unsigned short status2;
    unsigned short timer;
    unsigned short datablk;
    unsigned short gotocmd;
};

/* General */
#define SIMULATE 0xFFFF
#define MAX_REGISTRY_DEVICES 16
#define NUMBOARDS 4
#define NUMMODULES 4
#define NUMCARDS ((NUMBOARDS * NUMMODULES) + 1)

/* Modes */
#define BC_MODE_MCH 0x0000
#define RT_MODE_MCH 0x0100
#define BM_MODE_MCH 0x0200
#define BM_RT_MODE_MCH 0x0300

/* RT directions and command types */
#define TRANSMIT 1
#define RECEIVE 0
#define LEGAL 1
#define ILLEGAL 0
#define MODECODE 32
#define NOMODECODE 0
#define STANDARD_CMD 0
#define BRDCAST_CMD 1
#define MODE_CMD 2
#define BROADCAST_MODE_CMD 3
#define MODE 2

/* RT status clear modes */
#define STATIC 0
#define IMMEDIATE 1

/* BC control-word opcodes and flags */
#define END_OF_LIST 0x0000
#define SKIP_WITH_DELAY 0x1000
#define GOTO 0x2000
#define SENDMSG 0x4000
#define GOTO_MSG 0x2000
#define EXEC_BLK_CONTINUE 0x4000
#define EXEC_BLK_BRANCH 0x5000
#define EXEC_BLK_BRANCH_ON_COND 0x6000
#define RETRY_ON_COND 0x7000
#define RETRY_ON_COND_BRANCH 0x8000
#define RETRY_ON_COND_BRANCH_ALL_FAIL 0x9000
#define INTERRUPT_CONTINUE 0xA000
#define CALL 0xB000
#define RETURN_TO_CALL 0xC000
#define LOAD_MINOR_FRAME_TIMER 0xE000
#define RETURN_TO_BRANCH 0xF000
#define INVALID_OPCODE_MASK 0x0FFF

#define CW_BUS_A 0x0200
#define CW_BUS_B 0x0000
#define CW_RT2RT 0x0100
#define CW_NOT_RT2RT 0x0000
#define CW_RT_ERROR 0x0001
#define TRANSMIT_BIT 0x0400
#define WORD_CNT_MASK 0x001F

/* Condition codes accepted by Control_Word_MCH */
#define ALL_CCODES 0xFE
#define MESSAGE_ERROR 0x80
#define SWR_MESSAGE_ERROR 0x40
#define SWR_BUSY 0x20
#define SWR_TERMINAL_FLAG 0x10
#define SWR_SUBSYSFAIL 0x08
#define SWR_INSTRUM 0x04
#define SWR_SREQ 0x02
#define LOWEST_CCODE 0x02

/* Protocol selection */
#define MIL_STD_1553A 1
#define MIL_STD_1553B 2

/* Error codes used by the current vendor header */
#define einval -2
#define emode -3
#define sim_no_mem -5
#define enomsg -18
#define etimeoutreset -26
#define ewrngmodule -27
#define enomodule -28
#define ebadhandle -33
#define eboardtoomany -36
#define noirqset -53
#define ebadrtid -300
#define ebadchannel -301
#define ememerr -302
#define incompatible_parameters -303
#define ert2rtcmd -304

/* Simulation-side failure opening the virtual bus. */
#define eopensim -1001

#endif

#ifdef __cplusplus
extern "C" {
#endif

int Init_Module_MCH(usint device_num, usint module_num);
int Release_Module_MCH(int handle);
int Set_Mode_MCH(int handle, short mode);
int Set_Protocol_MCH(int handle, short mode);
int Stop_Card_MCH(int handle);
int Get_BIT_Value_MCH(int handle, usint* bitval);
int Get_Error_String_MCH(int errcode, int errlen, char* errstring);

int Set_RT_Num_MCH(int handle, short rtid);
int Load_Datablk_MCH(int handle, usint subaddress, usint modecode, usint* data);
int Read_Datablk_MCH(int handle, usint subaddress, usint modecode, usint* data,
                     short msgtype, short txorrx);
int Set_RT_Status_MCH(int handle, short status);
int Set_Status_Clear_MCH(int handle, short flag);
int Run_RT_MCH(int handle);
int Set_Interrupt_Mask_MCH(int handle, usint intr);
int Set_Subaddr_Int_MCH(int handle, usint subaddr, short txorrx, short msgtype,
                        short inttype);
int Get_Datablk_Accessed_MCH(int handle, unsigned short subaddr, short txorrx,
                             short msgtype, usint* accessed);
int Wait_For_Interrupt_MCH(int handle, unsigned int timeout);

int Set_BC_Cmd_MCH(int handle, usint cmdnum, struct CMDENTRY* entry);
int Get_BC_Cmd_MCH(int handle, usint cmdnum, struct CMDENTRY* entry);
int Load_BC_Datablk_MCH(int handle, usint blknum, usint wdcnt, usint* data);
int Read_Nav_Block_Sim(int handle, usint blknum, usint wdcnt, usint* data);
int Read_BC_Datablk_MCH(int handle, usint blknum, usint wdcnt, usint* data);
int Run_BC_MCH(int handle);
int Last_BC_Cmdnum_MCH(int handle, usint* cmdnum);
int Command_Word_MCH(int rtnum, int type, int subaddr, int numwords, usint* commandword);
int Control_Word_MCH(usint opcode, usint retrynum, usint bus, usint rt2rt_flag,
                     usint ccodes, usint* controlword);

#ifdef __cplusplus
}
#endif
