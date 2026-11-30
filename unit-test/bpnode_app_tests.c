/*
 * NASA Docket No. GSC-19,559-1, and identified as "Delay/Disruption Tolerant Networking 
 * (DTN) Bundle Protocol (BP) v7 Core Flight System (cFS) Application Build 7.0
 *
 * Licensed under the Apache License, Version 2.0 (the "License"); you may not use this 
 * file except in compliance with the License. You may obtain a copy of the License at 
 *
 * http://www.apache.org/licenses/LICENSE-2.0 
 *
 * Unless required by applicable law or agreed to in writing, software distributed under 
 * the License is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR CONDITIONS OF 
 * ANY KIND, either express or implied. See the License for the specific language 
 * governing permissions and limitations under the License. The copyright notice to be 
 * included in the software is as follows: 
 *
 * Copyright 2025 United States Government as represented by the Administrator of the 
 * National Aeronautics and Space Administration. All Rights Reserved.
 *
 */

/**
 * \file
 *  Unit tests for bpnode_app.c
 */

/*
** Include Files
*/

#include <stdlib.h>

#include "bplib.h"
#include "bpnode_test_utils.h"
#include "fwp_tablep.h"
#include "fwp_dp.h"

/* bpnode_app.c's malloc and free, renamed in unit-test/CMakeLists.txt */
void *UT_BPNode_Malloc(size_t Size);
void  UT_BPNode_Free(void *Ptr);

/* Blocks bpnode_app.c has allocated and not yet freed */
static int32 UT_BPNode_HeldBlocks;

void *UT_BPNode_Malloc(size_t Size)
{
    void *Ptr = malloc(Size);

    if (Ptr != NULL)
    {
        UT_BPNode_HeldBlocks++;
    }

    return Ptr;
}

void UT_BPNode_Free(void *Ptr)
{
    if (Ptr != NULL)
    {
        UT_BPNode_HeldBlocks--;
    }

    free(Ptr);
}

/*
** Function Definitions
*/

/* Test app main loop in nominal case */
void Test_BPNode_AppMain_Nominal(void)
{
    UT_SetDataBuffer(UT_KEY(CFE_PSP_MemSet), (void*) &BPNode_AppData, sizeof(BPNode_AppData_t), false);

    /*
     * BPNode_AppMain does not return a value,
     * but it has several internal decision points
     * that need to be exercised here.
     *
     * First call it in "nominal" mode where all
     * dependent calls should be successful by default.
     */
    BPNode_AppMain();

    UtAssert_STUB_COUNT(CFE_ES_ExitApp, 1);
    UtAssert_UINT32_EQ(BPNode_AppData.RunStatus, CFE_ES_RunStatus_APP_RUN);
}

/* Test app main loop after initialization failure */
void Test_BPNode_AppMain_FailedInit(void)
{
    /* Failure of BPNode_AppInit()*/
    UT_SetDeferredRetcode(UT_KEY(BPLib_NC_Init), 1, BPLIB_NC_INIT_ERR);

    BPNode_AppMain();

    UtAssert_UINT32_EQ(BPNode_AppData.RunStatus, CFE_ES_RunStatus_APP_ERROR);
}

/* Test app main loop after receiving a wakeup (but no command) */
void Test_BPNode_AppMain_WakeupRecvd(void)
{
    /* Receive wakeup message but no command */
    UT_SetDeferredRetcode(UT_KEY(CFE_ES_RunLoop), 1, true);
    UT_SetDeferredRetcode(UT_KEY(CFE_ES_RunLoop), 1, true);
    UT_SetDeferredRetcode(UT_KEY(CFE_ES_RunLoop), 1, true);
    UT_SetDeferredRetcode(UT_KEY(CFE_SB_ReceiveBuffer), 1, CFE_SUCCESS);        /* For wakeup pipe */
    UT_SetDeferredRetcode(UT_KEY(CFE_SB_ReceiveBuffer), 1, CFE_SB_NO_MESSAGE);  /* For command pipe */
    UT_SetDeferredRetcode(UT_KEY(CFE_SB_ReceiveBuffer), 1, CFE_SB_NO_MESSAGE);  /* For wakeup pipe */
    UT_SetDeferredRetcode(UT_KEY(CFE_SB_ReceiveBuffer), 1, CFE_SB_TIME_OUT);    /* For wakeup pipe */

    BPNode_AppMain();

    UtAssert_STUB_COUNT(CFE_SB_ReceiveBuffer, 4);
}

/* Test app main loop after wakeup pipe read error */
void Test_BPNode_AppMain_WakeupErr(void)
{
    /* Wakeup pipe read error */
    UT_SetDeferredRetcode(UT_KEY(CFE_ES_RunLoop), 1, true);
    UT_SetDeferredRetcode(UT_KEY(CFE_SB_ReceiveBuffer), 1, CFE_SB_PIPE_RD_ERR);

    BPNode_AppMain();

    UtAssert_STUB_COUNT(CFE_SB_ReceiveBuffer, 1);
    UtAssert_INT32_EQ(context_BPLib_EM_SendEvent[1].EventID, BPNODE_PIPE_ERR_EID);
    UtAssert_STRINGBUF_EQ("SB Pipe Read Error, App Will Exit", BPLIB_EM_EXPANDED_EVENT_SIZE,
                            context_BPLib_EM_SendEvent[1].Spec, BPLIB_EM_EXPANDED_EVENT_SIZE);
}

/* Test app main loop after command pipe read error */
void Test_BPNode_AppMain_CommandErr(void)
{
    /* Command pipe read error */
    UT_SetDeferredRetcode(UT_KEY(CFE_ES_RunLoop), 1, true);
    UT_SetDeferredRetcode(UT_KEY(CFE_SB_ReceiveBuffer), 1, CFE_SUCCESS);
    UT_SetDeferredRetcode(UT_KEY(CFE_SB_ReceiveBuffer), 1, CFE_SB_PIPE_RD_ERR);

    BPNode_AppMain();

    UtAssert_STUB_COUNT(CFE_SB_ReceiveBuffer, 2);
    UtAssert_INT32_EQ(context_BPLib_EM_SendEvent[1].EventID, BPNODE_PIPE_ERR_EID);
    UtAssert_STRINGBUF_EQ("SB Pipe Read Error, App Will Exit", BPLIB_EM_EXPANDED_EVENT_SIZE,
                            context_BPLib_EM_SendEvent[1].Spec, BPLIB_EM_EXPANDED_EVENT_SIZE);
}

/* Test app main loop after receiving one command */
void Test_BPNode_AppMain_CommandRecvd(void)
{
    CFE_SB_Buffer_t  Buf;
    CFE_SB_Buffer_t *BufPtr = &Buf;

    /* Successful receipt of one command */
    UT_SetDeferredRetcode(UT_KEY(CFE_ES_RunLoop), 1, true);
    UT_SetDeferredRetcode(UT_KEY(CFE_SB_ReceiveBuffer), 1, CFE_SUCCESS);
    UT_SetDeferredRetcode(UT_KEY(CFE_SB_ReceiveBuffer), 2, CFE_SB_NO_MESSAGE);
    UT_SetDataBuffer(UT_KEY(CFE_SB_ReceiveBuffer), &BufPtr, sizeof(BufPtr), false);
    UT_SetDataBuffer(UT_KEY(CFE_SB_ReceiveBuffer), &BufPtr, sizeof(BufPtr), false);

    BPNode_AppMain();

    UtAssert_STUB_COUNT(CFE_SB_ReceiveBuffer, 3);
    UtAssert_STUB_COUNT(BPA_DP_TaskPipe, 1);
    UtAssert_UINT32_EQ(BPNode_AppData.RunStatus, CFE_ES_RunStatus_APP_RUN);
}


/* Test wakeup process after receiving one command */
void Test_BPNode_WakeupProcess_CommandRecvd(void)
{
    CFE_SB_Buffer_t  Buf;
    CFE_SB_Buffer_t *BufPtr = &Buf;

    /* Successful receipt of one command */
    UT_SetDeferredRetcode(UT_KEY(CFE_SB_ReceiveBuffer), 2, CFE_SB_NO_MESSAGE);
    UT_SetDataBuffer(UT_KEY(CFE_SB_ReceiveBuffer), &BufPtr, sizeof(BufPtr), false);

    UtAssert_INT32_EQ(BPNode_WakeupProcess(), CFE_SUCCESS);

    UtAssert_STUB_COUNT(CFE_SB_ReceiveBuffer, 2);
    UtAssert_STUB_COUNT(BPA_DP_TaskPipe, 1);
    UtAssert_STUB_COUNT(BPLib_EM_SendEvent, 0);
}

/* Test wakeup process when storage operations can be skipped */
void Test_BPNode_WakeupProcess_NoStorOps(void)
{
    UT_SetDeferredRetcode(UT_KEY(CFE_SB_ReceiveBuffer), 1, CFE_SB_NO_MESSAGE);
    UT_SetDeferredRetcode(UT_KEY(BPNode_NotifGetCount), 1, BPNODE_MAX_EXP_WAKEUP_RATE - 1);

    UtAssert_INT32_EQ(BPNode_WakeupProcess(), CFE_SUCCESS);

    UtAssert_STUB_COUNT(CFE_SB_ReceiveBuffer, 1);
    UtAssert_STUB_COUNT(BPA_DP_TaskPipe, 0);
    UtAssert_STUB_COUNT(BPLib_EM_SendEvent, 0);
    UtAssert_STUB_COUNT(BPLib_STOR_FlushPending, 0);
}

/* Test wakeup process after failing NC Update */
void Test_BPNode_WakeupProcess_FailNCUpdate(void)
{
    int64 TimeNow = 123450000;
    UT_SetDataBuffer(UT_KEY(CFE_PSP_GetTime), (OS_time_t *) &TimeNow, 
                                                            sizeof(TimeNow), false);

    /* Fail BPLib NC Update */
    UT_SetDeferredRetcode(UT_KEY(BPLib_NC_ConfigUpdate), 1, BPLIB_ERROR);
    UT_SetDeferredRetcode(UT_KEY(CFE_SB_ReceiveBuffer), 1, CFE_SB_NO_MESSAGE);
    UT_SetDefaultReturnValue(UT_KEY(BPA_TABLEP_TableUpdate), BPLIB_SUCCESS);

    UtAssert_INT32_EQ(BPNode_WakeupProcess(), CFE_SUCCESS);

    UtAssert_STUB_COUNT(CFE_SB_ReceiveBuffer, 1);
    UtAssert_STUB_COUNT(BPA_DP_TaskPipe, 0);
    UtAssert_STUB_COUNT(BPLib_NC_ConfigUpdate, 1);
    UtAssert_STUB_COUNT(BPLib_EM_SendEvent, 1);
    UtAssert_INT32_EQ(context_BPLib_EM_SendEvent[0].EventID, BPNODE_NC_CFG_UPDATE_ERR_EID);
    UtAssert_STRINGBUF_EQ("Error managing configurations on wakeup, Status=0x%08X", BPLIB_EM_EXPANDED_EVENT_SIZE,
                            context_BPLib_EM_SendEvent[0].Spec, BPLIB_EM_EXPANDED_EVENT_SIZE);
}


/* Test wakeup process after receiving null buffer */
void Test_BPNode_WakeupProcess_NullBuf(void)
{
    CFE_SB_Buffer_t  Buf;
    CFE_SB_Buffer_t *BufPtr = &Buf;

    int64 TimeNow = 123450000;
    UT_SetDataBuffer(UT_KEY(CFE_PSP_GetTime), (OS_time_t *) &TimeNow, 
                                                            sizeof(TimeNow), false);

    /* Receipt of a null buffer */
    UT_SetDeferredRetcode(UT_KEY(CFE_SB_ReceiveBuffer), 2, CFE_SB_PIPE_RD_ERR);
    UT_SetDataBuffer(UT_KEY(CFE_SB_ReceiveBuffer), NULL, sizeof(BufPtr), false);

    UtAssert_INT32_EQ(BPNode_WakeupProcess(), CFE_SB_PIPE_RD_ERR);

    UtAssert_STUB_COUNT(CFE_SB_ReceiveBuffer, 2);
    UtAssert_STUB_COUNT(BPA_DP_TaskPipe, 0);
    UtAssert_STUB_COUNT(BPLib_EM_SendEvent, 0);
}

/* Test wakeup process after command receive error */
void Test_BPNode_WakeupProcess_RecvErr(void)
{
    /* Command receive error */
    UT_SetDeferredRetcode(UT_KEY(CFE_SB_ReceiveBuffer), 1, CFE_SB_PIPE_RD_ERR);

    UtAssert_INT32_EQ(BPNode_WakeupProcess(), CFE_SB_PIPE_RD_ERR);

    UtAssert_STUB_COUNT(CFE_SB_ReceiveBuffer, 1);
    UtAssert_STUB_COUNT(BPA_DP_TaskPipe, 0);
    UtAssert_STUB_COUNT(BPLib_EM_SendEvent, 0);
}

void Test_BPNode_WakeupProcess_TableUpdate_Nominal(void)
{
    CFE_Status_t Status;

    /* Force a successful configuration update */
    UT_SetDefaultReturnValue(UT_KEY(BPA_TABLEP_TableUpdate), BPLIB_TBL_UPDATED);
    UT_SetDefaultReturnValue(UT_KEY(BPLib_NC_ConfigUpdate), BPLIB_TBL_UPDATED);

    /* Exit receive buffer loop after 1 run */
    UT_SetDeferredRetcode(UT_KEY(CFE_SB_ReceiveBuffer), 1, CFE_SB_NO_MESSAGE);

    /* Run function under test */
    Status = BPNode_WakeupProcess();

    /* Verify a successful wake up */
    UtAssert_EQ(CFE_Status_t, Status, CFE_SUCCESS);

    /* Confirm that no events were issued */
    UtAssert_STUB_COUNT(BPLib_EM_SendEvent, 0);
}

void Test_BPNode_WakeupProcess_TableSuccess_Nominal(void)
{
    CFE_Status_t Status;

    /* Force the configuration updates to return success codes */
    UT_SetDefaultReturnValue(UT_KEY(BPA_TABLEP_TableUpdate), BPLIB_SUCCESS);
    UT_SetDefaultReturnValue(UT_KEY(BPLib_NC_ConfigUpdate), BPLIB_SUCCESS);

    /* Exit receive buffer loop after 1 run */
    UT_SetDeferredRetcode(UT_KEY(CFE_SB_ReceiveBuffer), 1, CFE_SB_NO_MESSAGE);

    /* Run the function under test */
    Status = BPNode_WakeupProcess();

    /* Check for a successfully return code */
    UtAssert_EQ(CFE_Status_t, Status, CFE_SUCCESS);
}

void Test_BPNode_WakeupProcess_TableUpdate_Error(void)
{
    CFE_Status_t Status;

    UT_SetDefaultReturnValue(UT_KEY(BPLib_NC_ConfigUpdate), BPLIB_SUCCESS);
    UT_SetDefaultReturnValue(UT_KEY(BPA_TABLEP_TableUpdate), BPLIB_ERROR);

    /* Exit receive buffer loop after first run */
    UT_SetDefaultReturnValue(UT_KEY(CFE_SB_ReceiveBuffer), CFE_SB_NO_MESSAGE);

    Status = BPNode_WakeupProcess();

    UtAssert_EQ(CFE_Status_t, Status, CFE_SUCCESS);

    BPNode_Test_Verify_Event(0, BPNODE_TBL_ADDR_ERR_EID,
                                "Error managing the configuration: ADUProxyTable on wakeup, Status=0x%08X");

    /* Show that the receive buffer was checked even after table error */
    UtAssert_STUB_COUNT(CFE_SB_ReceiveBuffer, 1);
}

/* Test app initialization in nominal case */
void Test_BPNode_AppInit_Nominal(void)
{
    UtAssert_INT32_EQ(BPNode_AppInit(), CFE_SUCCESS);

    UtAssert_STUB_COUNT(BPLib_EM_SendEvent, 1);
    UtAssert_INT32_EQ(context_BPLib_EM_SendEvent[0].EventID, BPNODE_INIT_INF_EID);

    #ifdef DEFAULT_UDP_CLA
    UtAssert_STRINGBUF_EQ("BPNode Initialized. Version %d.%d.%d.%d", BPLIB_EM_EXPANDED_EVENT_SIZE,
                            context_BPLib_EM_SendEvent[0].Spec, BPLIB_EM_EXPANDED_EVENT_SIZE);
    #else
    UtAssert_STRINGBUF_EQ("BPNode Initialized without default UDP CLA. Version %d.%d.%d.%d", BPLIB_EM_EXPANDED_EVENT_SIZE,
                            context_BPLib_EM_SendEvent[0].Spec, BPLIB_EM_EXPANDED_EVENT_SIZE);
    #endif /* DEFAULT_UDP_CLA */

    /* Verify that the BPLib init function was called */
    UtAssert_STUB_COUNT(BPLib_NC_Init, 1);
}

/* Test app initialization when FWP initialization fails */
void Test_BPNode_AppInit_FailedFwpInit(void)
{
    UT_SetDefaultReturnValue(UT_KEY(BPLib_NC_Init), BPLIB_NC_FWP_INIT_ERR);

    UtAssert_INT32_EQ(BPNode_AppInit(), BPLIB_NC_FWP_INIT_ERR);

    UtAssert_STUB_COUNT(CFE_ES_WriteToSysLog, 1);
}

/* Test app initialization after event management initialization failure */
void Test_BPNode_AppInit_FailedEMInit(void)
{
    UT_SetDefaultReturnValue(UT_KEY(BPLib_NC_Init), BPLIB_NC_EM_INIT_ERR);

    UtAssert_INT32_EQ(BPNode_AppInit(), BPLIB_NC_EM_INIT_ERR);

    UtAssert_STUB_COUNT(CFE_ES_WriteToSysLog, 1);
}

/* Test app initialization when NC initialization fails */
void Test_BPNode_AppInit_FailedNCInit(void)
{
    UT_SetDefaultReturnValue(UT_KEY(BPLib_NC_Init), BPLIB_NC_INIT_ERR);

    UtAssert_INT32_EQ(BPNode_AppInit(), BPLIB_NC_INIT_ERR);

    UtAssert_STUB_COUNT(BPLib_EM_SendEvent, 1);
    BPNode_Test_Verify_Event(0, BPNODE_BPLIB_INIT_ERR_EID,
                             "Error initializing BPLib, RC = %d");
}

/* Test app initialization after command pipe creation failure */
void Test_BPNode_AppInit_FailedCmdPipeCreate(void)
{
    /* Failure to create command pipe */
    UT_SetDeferredRetcode(UT_KEY(CFE_SB_CreatePipe), 1, CFE_SB_BAD_ARGUMENT);

    UtAssert_INT32_EQ(BPNode_AppInit(), CFE_SB_BAD_ARGUMENT);

    UtAssert_STUB_COUNT(BPLib_EM_SendEvent, 1);
    UtAssert_INT32_EQ(context_BPLib_EM_SendEvent[0].EventID, BPNODE_CR_CMD_PIPE_ERR_EID);
    UtAssert_STRINGBUF_EQ("Error creating SB Command Pipe, RC = 0x%08lX", BPLIB_EM_EXPANDED_EVENT_SIZE,
                            context_BPLib_EM_SendEvent[0].Spec, BPLIB_EM_EXPANDED_EVENT_SIZE);
}

/* Test app initialization after wakeup pipe creation failure */
void Test_BPNode_AppInit_FailedWakeupPipeCreate(void)
{
    /* Failure to create wakeup pipe */
    UT_SetDeferredRetcode(UT_KEY(CFE_SB_CreatePipe), 2, CFE_SB_BAD_ARGUMENT);

    UtAssert_INT32_EQ(BPNode_AppInit(), CFE_SB_BAD_ARGUMENT);

    UtAssert_STUB_COUNT(BPLib_EM_SendEvent, 1);
    UtAssert_INT32_EQ(context_BPLib_EM_SendEvent[0].EventID, BPNODE_CR_WKP_PIPE_ERR_EID);
    UtAssert_STRINGBUF_EQ("Error creating SB Wakeup Pipe, RC = 0x%08lX", BPLIB_EM_EXPANDED_EVENT_SIZE,
                            context_BPLib_EM_SendEvent[0].Spec, BPLIB_EM_EXPANDED_EVENT_SIZE);
}

/* Test app initialization after failure to subscribe to commands */
void Test_BPNode_AppInit_FailedCommandSub(void)
{
    /* Failure to subscribe to commands */
    UT_SetDeferredRetcode(UT_KEY(CFE_SB_SubscribeEx), 1, CFE_SB_BAD_ARGUMENT);

    UtAssert_INT32_EQ(BPNode_AppInit(), CFE_SB_BAD_ARGUMENT);

    UtAssert_STUB_COUNT(BPLib_EM_SendEvent, 1);
    UtAssert_INT32_EQ(context_BPLib_EM_SendEvent[0].EventID, BPNODE_SUB_CMD_ERR_EID);
    UtAssert_STRINGBUF_EQ("Error subscribing to Commands, RC = 0x%08lX", BPLIB_EM_EXPANDED_EVENT_SIZE,
                            context_BPLib_EM_SendEvent[0].Spec, BPLIB_EM_EXPANDED_EVENT_SIZE);
}

/* Test app initialization after failure to subscribe to wakeups */
void Test_BPNode_AppInit_FailedWakeupSub(void)
{
    /* Failure to subscribe to wakeups */
    UT_SetDeferredRetcode(UT_KEY(CFE_SB_SubscribeEx), 1, CFE_SUCCESS);
    UT_SetDeferredRetcode(UT_KEY(CFE_SB_SubscribeEx), 1, CFE_SB_BAD_ARGUMENT);

    UtAssert_INT32_EQ(BPNode_AppInit(), CFE_SB_BAD_ARGUMENT);

    UtAssert_STUB_COUNT(BPLib_EM_SendEvent, 1);
    UtAssert_INT32_EQ(context_BPLib_EM_SendEvent[0].EventID, BPNODE_SUB_WKP_ERR_EID);
    UtAssert_STRINGBUF_EQ("Error subscribing to wakeup messages, RC = 0x%08lX", BPLIB_EM_EXPANDED_EVENT_SIZE,
                            context_BPLib_EM_SendEvent[0].Spec, BPLIB_EM_EXPANDED_EVENT_SIZE);
}

/* Test app initialization after failure to create ADU in child tasks */
void Test_BPNode_AppInit_FailedAduInTasks(void)
{
    UT_SetDeferredRetcode(UT_KEY(BPNode_AduInCreateTasks), 1, CFE_ES_ERR_CHILD_TASK_CREATE);

    UtAssert_INT32_EQ(BPNode_AppInit(), CFE_ES_ERR_CHILD_TASK_CREATE);
}

/* Test app initialization after failure to create ADU out child tasks */
void Test_BPNode_AppInit_FailedAduOutTasks(void)
{
    UT_SetDeferredRetcode(UT_KEY(BPNode_AduOutCreateTasks), 1, CFE_ES_ERR_CHILD_TASK_CREATE);

    UtAssert_INT32_EQ(BPNode_AppInit(), CFE_ES_ERR_CHILD_TASK_CREATE);
}

/* Test app initialization after failure to create maintenance task */
void Test_BPNode_AppInit_FailedMaintTask(void)
{
    UT_SetDeferredRetcode(UT_KEY(BPNode_MaintCreateTask), 1, CFE_ES_ERR_CHILD_TASK_CREATE);

    UtAssert_INT32_EQ(BPNode_AppInit(), CFE_ES_ERR_CHILD_TASK_CREATE);
}

/* Test adding one application automatically at startup */
void Test_BPNode_AppInit_AutoAddApp(void)
{
    /* Set channel 0 to be added automatically */
    TestChanTbl.Configs[0].AddAutomatically = true;

    UtAssert_INT32_EQ(BPNode_AppInit(), CFE_SUCCESS);
    UtAssert_INT32_EQ(context_BPLib_EM_SendEvent[0].EventID, BPNODE_AUTO_ADD_APP_INF_EID);
    UtAssert_STRINGBUF_EQ("Automatically added app configurations for ChanId=%d", BPLIB_EM_EXPANDED_EVENT_SIZE,
                            context_BPLib_EM_SendEvent[0].Spec, BPLIB_EM_EXPANDED_EVENT_SIZE);
    UtAssert_STUB_COUNT(BPLib_PI_AddApplication, 1);
    UtAssert_STUB_COUNT(BPLib_PI_StartApplication, 1);
}

/* Test adding one application automatically at startup failed */
void Test_BPNode_AppInit_AutoAddAppFail(void)
{
    /* Set channel 0 to be added automatically */
    TestChanTbl.Configs[0].AddAutomatically = true;

    UT_SetDeferredRetcode(UT_KEY(BPLib_PI_StartApplication), 1, BPLIB_ERROR);

    UtAssert_INT32_EQ(BPNode_AppInit(), BPLIB_ERROR);
    UtAssert_STUB_COUNT(BPLib_EM_SendEvent, 0);
    UtAssert_STUB_COUNT(BPLib_PI_AddApplication, 1);
    UtAssert_STUB_COUNT(BPLib_PI_StartApplication, 1);
}

/* Test app initialization in nominal case */
void Test_BPNode_AppInit_FailedClaIn(void)
{
    UT_SetDeferredRetcode(UT_KEY(BPNode_ClaInCreateTasks), 1, CFE_ES_ERR_RESOURCEID_NOT_VALID);

    UtAssert_INT32_EQ(BPNode_AppInit(), CFE_ES_ERR_RESOURCEID_NOT_VALID);
    UtAssert_STUB_COUNT(BPLib_EM_SendEvent, 0);
}

/* Test app initialization in nominal case */
void Test_BPNode_AppInit_FailedClaOut(void)
{
    UT_SetDeferredRetcode(UT_KEY(BPNode_ClaOutCreateTasks), 1, CFE_ES_ERR_RESOURCEID_NOT_VALID);

    UtAssert_INT32_EQ(BPNode_AppInit(), CFE_ES_ERR_RESOURCEID_NOT_VALID);
    UtAssert_STUB_COUNT(BPLib_EM_SendEvent, 0);

}

/* Test gen worker task initialization failure */
void Test_BPNode_AppInit_FailedGenWrkr(void)
{
    UT_SetDeferredRetcode(UT_KEY(BPNode_GenWorkerCreateTasks), 1, CFE_ES_ERR_RESOURCEID_NOT_VALID);

    UtAssert_INT32_EQ(BPNode_AppInit(), CFE_ES_ERR_RESOURCEID_NOT_VALID);
    UtAssert_STUB_COUNT(BPLib_EM_SendEvent, 0);

}

/* Test delete handler installation failure */
void Test_BPNode_AppInit_InstallDelHandler(void)
{
    UT_SetDeferredRetcode(UT_KEY(OS_TaskInstallDeleteHandler), 1, OS_ERR_INVALID_ID);

    UtAssert_INT32_EQ(BPNode_AppInit(), OS_ERR_INVALID_ID);
    UtAssert_STUB_COUNT(BPLib_EM_SendEvent, 1);
    UtAssert_INT32_EQ(context_BPLib_EM_SendEvent[0].EventID, BPNODE_DEL_HANDLER_ERR_EID);
    UtAssert_STRINGBUF_EQ("Failed to install delete handler. Error = 0x%08X", BPLIB_EM_EXPANDED_EVENT_SIZE,
                            context_BPLib_EM_SendEvent[0].Spec, BPLIB_EM_EXPANDED_EVENT_SIZE);

}

void Test_BPNode_AppInit_WorkNotifErr(void)
{
    UT_SetDeferredRetcode(UT_KEY(BPNode_NotifInit), 1, OS_ERROR);

    UtAssert_INT32_EQ(BPNode_AppInit(), OS_ERROR);
    BPNode_Test_Verify_Event(0, BPNODE_INIT_WORK_NOTIF_ERR_EID, 
                                "Error creating child task start work notification, RC = %d");
}

void Test_BPNode_AppInit_InitNotifErr(void)
{
    UT_SetDeferredRetcode(UT_KEY(BPNode_NotifInit), 1, OS_SUCCESS);
    UT_SetDeferredRetcode(UT_KEY(BPNode_NotifInit), 1, OS_ERROR);

    UtAssert_INT32_EQ(BPNode_AppInit(), OS_ERROR);
    BPNode_Test_Verify_Event(0, BPNODE_INIT_INIT_NOTIF_ERR_EID, 
                                "Error creating child task init notification, RC = %d");
}

void Test_BPNode_AppInit_ExitNotifErr(void)
{
    UT_SetDeferredRetcode(UT_KEY(BPNode_NotifInit), 1, OS_SUCCESS);
    UT_SetDeferredRetcode(UT_KEY(BPNode_NotifInit), 1, OS_SUCCESS);
    UT_SetDeferredRetcode(UT_KEY(BPNode_NotifInit), 1, OS_ERROR);

    UtAssert_INT32_EQ(BPNode_AppInit(), OS_ERROR);
    BPNode_Test_Verify_Event(0, BPNODE_INIT_EXIT_NOTIF_ERR_EID, 
                                "Error creating child task exit notification, RC = %d");
}

void Test_BPNode_AppInit_StorNotifErr(void)
{
    UT_SetDeferredRetcode(UT_KEY(BPNode_NotifInit), 1, OS_SUCCESS);
    UT_SetDeferredRetcode(UT_KEY(BPNode_NotifInit), 1, OS_SUCCESS);
    UT_SetDeferredRetcode(UT_KEY(BPNode_NotifInit), 1, OS_SUCCESS);
    UT_SetDeferredRetcode(UT_KEY(BPNode_NotifInit), 1, OS_ERROR);

    UtAssert_INT32_EQ(BPNode_AppInit(), OS_ERROR);
    BPNode_Test_Verify_Event(0, BPNODE_INIT_STOR_NOTIF_ERR_EID, 
                                "Error creating child task storage notification, RC = %d");
}

void Test_BPNode_AppInit_NotifWaitErr(void)
{
    UT_SetDeferredRetcode(UT_KEY(BPNode_NotifWaitExact), 1, OS_ERROR);

    UtAssert_INT32_EQ(BPNode_AppInit(), OS_ERROR);
    BPNode_Test_Verify_Event(0, BPNODE_INIT_NOTIF_ERR_EID, 
                                "Only %d child tasks detected, expected %d. Error = %d.");
}

/* Test app exit in nominal case */
void Test_BPNode_AppExit_Nominal(void)
{
    uint8 i;

    BPNode_AppExit();

    for (i = 0; i < BPLIB_MAX_NUM_CHANNELS; i++)
    {
        UtAssert_UINT32_EQ(BPNode_AppData.AduOutData[i].TaskData.RunStatus, CFE_ES_RunStatus_APP_EXIT);
        UtAssert_UINT32_EQ(BPNode_AppData.AduInData[i].TaskData.RunStatus, CFE_ES_RunStatus_APP_EXIT);
    }

    for (i = 0; i < BPLIB_MAX_NUM_CONTACTS; i++)
    {
        UtAssert_UINT32_EQ(BPNode_AppData.ClaOutData[i].TaskData.RunStatus, CFE_ES_RunStatus_APP_EXIT);
        UtAssert_UINT32_EQ(BPNode_AppData.ClaInData[i].TaskData.RunStatus, CFE_ES_RunStatus_APP_EXIT);
    }

    for (i = 0; i < BPNODE_NUM_GEN_WRKR_TASKS; i++)
    {
        UtAssert_UINT32_EQ(BPNode_AppData.GenWorkerData[i].TaskData.RunStatus, CFE_ES_RunStatus_APP_EXIT);
    }

    UtAssert_STUB_COUNT(CFE_ES_WriteToSysLog, 1);
    UtAssert_INT32_EQ(context_BPLib_EM_SendEvent[0].EventID, BPNODE_EXIT_CRIT_EID);
    UtAssert_STRINGBUF_EQ("App terminating, error = %d", BPLIB_EM_EXPANDED_EVENT_SIZE,
                            context_BPLib_EM_SendEvent[0].Spec, BPLIB_EM_EXPANDED_EVENT_SIZE);
}

/* Test that BPNode_AppInit frees the memory pool when it fails before installing BPNode_AppExit */
void Test_BPNode_AppInit_FailureFreesMemPool(void)
{
    struct
    {
        const char   *Where;
        UT_EntryKey_t FuncKey;
        int32         FailingCall;
        int32         Retcode;
    } Cases[] = {
        {"BPLib_NC_Init", UT_KEY(BPLib_NC_Init), 1, BPLIB_NC_INIT_ERR},
        {"command pipe creation", UT_KEY(CFE_SB_CreatePipe), 1, CFE_SB_BAD_ARGUMENT},
        {"wakeup pipe creation", UT_KEY(CFE_SB_CreatePipe), 2, CFE_SB_BAD_ARGUMENT},
        {"command subscription", UT_KEY(CFE_SB_SubscribeEx), 1, CFE_SB_BAD_ARGUMENT},
        {"wakeup subscription", UT_KEY(CFE_SB_SubscribeEx), 2, CFE_SB_BAD_ARGUMENT},
        {"start-work notification", UT_KEY(BPNode_NotifInit), 1, OS_ERROR},
        {"task-init notification", UT_KEY(BPNode_NotifInit), 2, OS_ERROR},
        {"task-exit notification", UT_KEY(BPNode_NotifInit), 3, OS_ERROR},
        {"clean-storage notification", UT_KEY(BPNode_NotifInit), 4, OS_ERROR},
        {"ADU in task creation", UT_KEY(BPNode_AduInCreateTasks), 1, CFE_ES_ERR_CHILD_TASK_CREATE},
        {"ADU out task creation", UT_KEY(BPNode_AduOutCreateTasks), 1, CFE_ES_ERR_CHILD_TASK_CREATE},
        {"CLA in task creation", UT_KEY(BPNode_ClaInCreateTasks), 1, CFE_ES_ERR_CHILD_TASK_CREATE},
        {"CLA out task creation", UT_KEY(BPNode_ClaOutCreateTasks), 1, CFE_ES_ERR_CHILD_TASK_CREATE},
        {"generic worker task creation", UT_KEY(BPNode_GenWorkerCreateTasks), 1, CFE_ES_ERR_CHILD_TASK_CREATE},
        {"maintenance task creation", UT_KEY(BPNode_MaintCreateTask), 1, CFE_ES_ERR_CHILD_TASK_CREATE},
        {"waiting for the child tasks", UT_KEY(BPNode_NotifWaitExact), 1, OS_ERROR},
        {"delete handler installation", UT_KEY(OS_TaskInstallDeleteHandler), 1, OS_ERR_INVALID_ID},
    };
    size_t       i;
    int32        HeldBefore;
    CFE_Status_t Status;

    for (i = 0; i < sizeof(Cases) / sizeof(Cases[0]); i++)
    {
        BPNode_UT_Setup();
        UT_SetDeferredRetcode(Cases[i].FuncKey, Cases[i].FailingCall, Cases[i].Retcode);

        HeldBefore = UT_BPNode_HeldBlocks;
        Status     = BPNode_AppInit();

        UtAssert_True(Status == Cases[i].Retcode, "BPNode_AppInit fails at %s (Status = %ld, expected %ld)",
                      Cases[i].Where, (long)Status, (long)Cases[i].Retcode);
        UtAssert_True(UT_BPNode_HeldBlocks == HeldBefore,
                      "BPNode_AppInit frees the memory pool after failing at %s (%ld block(s) still held)",
                      Cases[i].Where, (long)(UT_BPNode_HeldBlocks - HeldBefore));
    }
}

/* Test that after a failure past the delete handler, BPNode_AppExit alone frees the pool */
void Test_BPNode_AppInit_LateFailureLeavesPoolToAppExit(void)
{
    int32 HeldBefore = UT_BPNode_HeldBlocks;

    TestChanTbl.Configs[0].AddAutomatically = true;
    UT_SetDeferredRetcode(UT_KEY(BPLib_PI_StartApplication), 1, BPLIB_ERROR);

    UtAssert_INT32_EQ(BPNode_AppInit(), BPLIB_ERROR);
    UtAssert_INT32_EQ(UT_BPNode_HeldBlocks - HeldBefore, 1);

    BPNode_AppExit();
    UtAssert_INT32_EQ(UT_BPNode_HeldBlocks - HeldBefore, 0);
}

/* Test that BPNode_AppExit frees the memory pool after a successful init */
void Test_BPNode_AppExit_FreesMemPool(void)
{
    int32 HeldBefore = UT_BPNode_HeldBlocks;

    UtAssert_INT32_EQ(BPNode_AppInit(), CFE_SUCCESS);
    UtAssert_INT32_EQ(UT_BPNode_HeldBlocks - HeldBefore, 1);

    BPNode_AppExit();
    UtAssert_INT32_EQ(UT_BPNode_HeldBlocks - HeldBefore, 0);
}

/* Test app exit in nominal case */
void Test_BPNode_AppExit_NotifErr(void)
{
    UT_SetDefaultReturnValue(UT_KEY(BPNode_NotifWaitExact), OS_ERROR);

    UtAssert_VOIDCALL(BPNode_AppExit());

    BPNode_Test_Verify_Event(1, BPNODE_EXIT_NOTIF_CRT_EID, 
                                "Only %d child tasks have exited, expected %d. Error = %d.");
    UtAssert_STUB_COUNT(BPLib_EM_SendEvent, 2);
}

/* Register the test cases to execute with the unit test tool */
void UtTest_Setup(void)
{
    ADD_TEST(Test_BPNode_AppMain_Nominal);
    ADD_TEST(Test_BPNode_AppMain_FailedInit);
    ADD_TEST(Test_BPNode_AppMain_WakeupRecvd);
    ADD_TEST(Test_BPNode_AppMain_WakeupErr);
    ADD_TEST(Test_BPNode_AppMain_CommandErr);
    ADD_TEST(Test_BPNode_AppMain_CommandRecvd);

    ADD_TEST(Test_BPNode_WakeupProcess_CommandRecvd);
    ADD_TEST(Test_BPNode_WakeupProcess_NoStorOps);
    ADD_TEST(Test_BPNode_WakeupProcess_FailNCUpdate);
    ADD_TEST(Test_BPNode_WakeupProcess_NullBuf);
    ADD_TEST(Test_BPNode_WakeupProcess_RecvErr);
    ADD_TEST(Test_BPNode_WakeupProcess_TableUpdate_Nominal);
    ADD_TEST(Test_BPNode_WakeupProcess_TableSuccess_Nominal);
    ADD_TEST(Test_BPNode_WakeupProcess_TableUpdate_Error);

    ADD_TEST(Test_BPNode_AppInit_Nominal);
    ADD_TEST(Test_BPNode_AppInit_FailedFwpInit);
    ADD_TEST(Test_BPNode_AppInit_FailedEMInit);
    ADD_TEST(Test_BPNode_AppInit_FailedNCInit);
    ADD_TEST(Test_BPNode_AppInit_FailedCmdPipeCreate);
    ADD_TEST(Test_BPNode_AppInit_FailedWakeupPipeCreate);
    ADD_TEST(Test_BPNode_AppInit_FailedCommandSub);
    ADD_TEST(Test_BPNode_AppInit_FailedWakeupSub);
    ADD_TEST(Test_BPNode_AppInit_FailedAduInTasks);
    ADD_TEST(Test_BPNode_AppInit_FailedAduOutTasks);
    ADD_TEST(Test_BPNode_AppInit_FailedMaintTask);
    ADD_TEST(Test_BPNode_AppInit_AutoAddApp);
    ADD_TEST(Test_BPNode_AppInit_AutoAddAppFail);
    ADD_TEST(Test_BPNode_AppInit_FailedClaIn);
    ADD_TEST(Test_BPNode_AppInit_FailedClaOut);
    ADD_TEST(Test_BPNode_AppInit_FailedGenWrkr);
    ADD_TEST(Test_BPNode_AppInit_InstallDelHandler);
    ADD_TEST(Test_BPNode_AppInit_WorkNotifErr);
    ADD_TEST(Test_BPNode_AppInit_InitNotifErr);
    ADD_TEST(Test_BPNode_AppInit_ExitNotifErr);
    ADD_TEST(Test_BPNode_AppInit_NotifWaitErr);
    ADD_TEST(Test_BPNode_AppInit_StorNotifErr);
    
    ADD_TEST(Test_BPNode_AppExit_Nominal);
    ADD_TEST(Test_BPNode_AppExit_NotifErr);
    ADD_TEST(Test_BPNode_AppInit_FailureFreesMemPool);
    ADD_TEST(Test_BPNode_AppInit_LateFailureLeavesPoolToAppExit);
    ADD_TEST(Test_BPNode_AppExit_FreesMemPool);
}