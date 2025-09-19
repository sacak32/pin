/*
 * Copyright (C) 2004-2021 Intel Corporation.
 * SPDX-License-Identifier: MIT
 */

/*! @file
 *  This file contains an ISA-portable PIN tool for tracing memory accesses.
 */

#include "pin.H"
#include <iostream>
#include <fstream>
#include <iomanip>
#include <atomic>
#include <cstdio> 
using std::cerr;
using std::dec;
using std::endl;
using std::hex;
using std::ios;
using std::setw;
using std::string;

#define TEXT_VMA_BASE     0x1380
#define LOCK_OFFSET       (0x1370 - TEXT_VMA_BASE)
#define UNLOCK_OFFSET     (0x12a0 - TEXT_VMA_BASE)
#define BARRIER_OFFSET    (0x1200 - TEXT_VMA_BASE)

/* ===================================================================== */
/* Global Variables */
/* ===================================================================== */
const uint64_t THREAD_COUNT = 16;
const uint64_t TOTAL_INSTRUCTIONS = 10000000;
constexpr size_t BUF_SIZE = 1 << 20; // 1 MB per thread

char* threadBufs[THREAD_COUNT + 1];
size_t threadBufPos[THREAD_COUNT + 1] = {0};

bool roi_enabled = true;
volatile bool stopTracing = false;

std::string benchmark = "test";
std::ofstream TraceFile;
std::ofstream TraceFiles[THREAD_COUNT+1];

std::atomic<uint64_t> totalInstCnt(0);
uint64_t instCnt[THREAD_COUNT+1] = {0};
uint64_t lrCnt[THREAD_COUNT+1] = {0};
uint64_t lwCnt[THREAD_COUNT+1] = {0};
uint64_t rrCnt[THREAD_COUNT+1] = {0};
uint64_t rwCnt[THREAD_COUNT+1] = {0};
uint64_t lockCnt[THREAD_COUNT+1] = {0};
uint64_t unlockCnt[THREAD_COUNT+1] = {0};
uint64_t barrierCnt[THREAD_COUNT+1] = {0};
uint64_t cycles[THREAD_COUNT+1] = {0};

static VOID* WriteAddr;

ADDRINT lock_ip = 0;
ADDRINT unlock_ip = 0;
ADDRINT barrier_ip = 0;
/* ===================================================================== */
/* Commandline Switches */
/* ===================================================================== */

KNOB< string > KnobOutputFile(KNOB_MODE_WRITEONCE, "pintool", "o", benchmark + "/out", "specify trace file name");
KNOB< BOOL > KnobValues(KNOB_MODE_WRITEONCE, "pintool", "values", "1", "Output memory values reads and written");

/* ===================================================================== */
/* Print Help Message                                                    */
/* ===================================================================== */

static INT32 Usage()
{
    cerr << "This tool produces a memory address trace.\n"
            "For each (dynamic) instruction reading or writing to memory the the ip and ea are recorded\n"
            "\n";

    cerr << KNOB_BASE::StringKnobSummary();

    cerr << endl;

    return -1;
}

static bool isGlobal(uintptr_t address) {
    return (address >= 0x7ffff70c1010 && address <= 0x7ffff7c9100f) ||
(address >= 0x7ffff5e71010 && address <= 0x7ffff70c080f) ||
(address >= 0x7ffff3fec010 && address <= 0x7ffff5e7080f) ||
(address >= 0x7ffff3c1b010 && address <= 0x7ffff3feb90f) ||
(address >= 0x7ffff384a010 && address <= 0x7ffff3c1a90f) ||
(address >= 0x555556e102b0 && address <= 0x555556e1032f) ||
(address >= 0x555556e10340 && address <= 0x555556e10367) ||
(address >= 0x555556e10370 && address <= 0x555556e10397) ||
(address >= 0x555556e103a0 && address <= 0x555556e103c7) ||
(address >= 0x555556e103d0 && address <= 0x555556e103f7) ||
(address >= 0x555556e10400 && address <= 0x555556e10427) ||
(address >= 0x555556e10430 && address <= 0x555556e10457) ||
(address >= 0x555556e10460 && address <= 0x555556e10487) ||
(address >= 0x555556e10490 && address <= 0x555556e104b7) ||
(address >= 0x555556e104c0 && address <= 0x555556e104e7) ||
(address >= 0x555556e104f0 && address <= 0x555556e10517) ||
(address >= 0x555556e10520 && address <= 0x555556e10547) ||
(address >= 0x555556e10550 && address <= 0x555556e10577) ||
(address >= 0x555556e10580 && address <= 0x555556e105a7) ||
(address >= 0x555556e105b0 && address <= 0x555556e105d7) ||
(address >= 0x555556e105e0 && address <= 0x555556e10607) ||
(address >= 0x555556e10610 && address <= 0x555556e10637);
}

inline char* u64toa(uint64_t val, char* buf) {
    char* ptr = buf;
    if (val == 0) {
        *ptr++ = '0';
    } else {
        char* start = ptr;
        while (val) {
            *ptr++ = '0' + (val % 10);
            val /= 10;
        }
        std::reverse(start, ptr);
    }
    *ptr = '\0';
    return ptr;
}

void WriteTextTrace(THREADID tid, uint64_t cycle, char op, uint64_t addr, char type) {
    char* buf = threadBufs[tid];
    size_t& pos = threadBufPos[tid];

    // Ensure we have enough room
    if (pos + 64 > BUF_SIZE) {
        TraceFiles[tid].write(buf, pos);
        pos = 0;
    }

    char* p = buf + pos;

    // Format line: cycle op addr type\n
    p = u64toa(cycle, p); *p++ = ' ';
    *p++ = op;            *p++ = ' ';
    p = u64toa(addr, p);  *p++ = ' ';
    *p++ = type;          *p++ = '\n';

    pos = p - buf;
}

static VOID CheckFinish() {
    if (!stopTracing && (totalInstCnt >= TOTAL_INSTRUCTIONS)) {
        stopTracing = true;
        PIN_ExitApplication(0);  // Clean exit
    }
}

// Called before pthread_mutex_lock
static VOID RecordLock(ADDRINT ip, ADDRINT addr, THREADID tid) {
    lockCnt[tid]++;
}

// Called before pthread_mutex_unlock
static VOID RecordUnlock(ADDRINT ip, ADDRINT addr, THREADID tid) {
    unlockCnt[tid]++;
}

// Called before pthread_mutex_unlock
static VOID RecordBarrier(ADDRINT ip, ADDRINT addr, THREADID tid) {
    barrierCnt[tid]++;
}

static VOID RecordMem(VOID* ip, VOID* addr, THREADID threadId, CHAR op) {
    if (stopTracing) return;

    // Print trace
	uintptr_t address = (uintptr_t)addr;
    // uintptr_t finalAddr = isGlobal(address) ? address + 68719476736 : address;
	// char type = isGlobal(address) ? 'R' : 'L';
    // TraceFiles[threadId] << cycles[threadId] << " " << op << " " << finalAddr << " " << type << endl;
    // WriteTextTrace(threadId, cycles[threadId], op, finalAddr, type);
    // char buf[20];
    // fast_itoa(cycles[threadId], buf);
    // TraceFiles[threadId].write(buf, std::strlen(buf));
    // TraceFiles[threadId].write(" R ", 3);
    // fast_itoa(address, buf);
    // TraceFiles[threadId].write(buf, std::strlen(buf));
    // TraceFiles[threadId].write("\n", 1);

    // Clecr cycles
    cycles[threadId] = 0;

    // Increment counters
    bool global = isGlobal(address);
    bool read = op == 'R';
    if (!global && read)
        lrCnt[threadId]++;
    else if (!global && !read)
        lwCnt[threadId]++;
    else if (global && read)
        rrCnt[threadId]++;
    else
        rwCnt[threadId]++;
}

static VOID RecordWriteAddr(VOID* addr) { WriteAddr = addr; }

static VOID RecordMemWrite(VOID* ip, THREADID threadId) { RecordMem(ip, WriteAddr, threadId, 'W'); }

static VOID RecordInstruction(THREADID threadId) {
    if (stopTracing) return;

    totalInstCnt++;
    instCnt[threadId]++;
    cycles[threadId]++;

    CheckFinish();
}

// Set lock/unlock instruction pointers based on image base + offset
VOID ImageLoad(IMG img, VOID *v) {
    if (!IMG_IsMainExecutable(img))
        return;

    for (SEC sec = IMG_SecHead(img); SEC_Valid(sec); sec = SEC_Next(sec)) {
        if (SEC_Name(sec) == ".text") {
            ADDRINT text_start = SEC_Address(sec);
            lock_ip    = text_start + LOCK_OFFSET;
            unlock_ip  = text_start + UNLOCK_OFFSET;
            barrier_ip = text_start + BARRIER_OFFSET;
        }
    }
}

VOID Instruction(INS ins, VOID* v)
{   
    // Region of Interest
    if (INS_Opcode(ins) == XED_ICLASS_CPUID) {
        // Insert call to decide ROI based on EAX value at runtime
        INS_InsertCall(ins, IPOINT_BEFORE, (AFUNPTR)+[](CONTEXT *ctx) {
            ADDRINT eax_val = PIN_GetContextReg(ctx, REG_GAX);
            if (eax_val == 0x11111111) {
                roi_enabled = true;
            } else if (eax_val == 0x22222222) {
                roi_enabled = false;
            }
        }, IARG_CONST_CONTEXT, IARG_END);
    }

    // Lock/Unlock/Barrier Handling
    ADDRINT ip = INS_Address(ins);
    if (ip == lock_ip) {
        INS_InsertCall(ins, IPOINT_BEFORE, (AFUNPTR)RecordLock, IARG_INST_PTR, IARG_REG_VALUE, REG_RDI, IARG_THREAD_ID, IARG_END);
    } else if (ip == unlock_ip) {
        INS_InsertCall(ins, IPOINT_BEFORE, (AFUNPTR)RecordUnlock, IARG_INST_PTR, IARG_REG_VALUE, REG_RDI, IARG_THREAD_ID, IARG_END);
    } else if (ip == barrier_ip) {
        INS_InsertCall(ins, IPOINT_BEFORE, (AFUNPTR)RecordBarrier, IARG_INST_PTR, IARG_REG_VALUE, REG_RDI, IARG_THREAD_ID, IARG_END);
    }

    // instruments loads using a predicated call, i.e.
    // the call happens iff the load will be actually executed
    if (roi_enabled) {
        if ((INS_IsMemoryRead(ins) || INS_IsMemoryWrite(ins)) && INS_IsStandardMemop(ins)) {
            if (INS_IsMemoryRead(ins))
            {
                INS_InsertPredicatedCall(ins, IPOINT_BEFORE, (AFUNPTR)RecordMem, IARG_INST_PTR, IARG_MEMORYREAD_EA, IARG_THREAD_ID, 
                                        IARG_UINT32, 'R', IARG_END);
            }

            if (INS_HasMemoryRead2(ins))
            {
                INS_InsertPredicatedCall(ins, IPOINT_BEFORE, (AFUNPTR)RecordMem, IARG_INST_PTR, IARG_MEMORYREAD2_EA, IARG_THREAD_ID, 
                                        IARG_UINT32, 'R', IARG_END);
            }

            // instruments stores using a predicated call, i.e.
            // the call happens iff the store will be actually executed
            if (INS_IsMemoryWrite(ins))
            {
                INS_InsertPredicatedCall(ins, IPOINT_BEFORE, (AFUNPTR)RecordWriteAddr, IARG_MEMORYWRITE_EA, IARG_END);

                if (INS_IsValidForIpointAfter(ins))
                {
                    INS_InsertCall(ins, IPOINT_AFTER, (AFUNPTR)RecordMemWrite, IARG_INST_PTR, IARG_THREAD_ID, IARG_END);
                }
                if (INS_IsValidForIpointTakenBranch(ins))
                {
                    INS_InsertCall(ins, IPOINT_TAKEN_BRANCH, (AFUNPTR)RecordMemWrite, IARG_INST_PTR, IARG_THREAD_ID, IARG_END);
                }
            }
        }

        // For all instructions
        INS_InsertCall(ins, IPOINT_BEFORE, (AFUNPTR)RecordInstruction, IARG_THREAD_ID, IARG_END);
    }
}

/* ===================================================================== */
VOID Fini(INT32 code, VOID* v)
{
    uint64_t totalLrCnt = 0;
    uint64_t totalLwCnt = 0;
    uint64_t totalRrCnt = 0;
    uint64_t totalRwCnt = 0;
    uint64_t totalLockCnt = 0;
    uint64_t totalUnlockCnt = 0;
    uint64_t totalBarrierCnt = 0;
    for (uint32_t i = 0; i <= THREAD_COUNT; i++) {
        totalLrCnt      += lrCnt[i];
        totalLwCnt      += lwCnt[i];
        totalRrCnt      += rrCnt[i];
        totalRwCnt      += rwCnt[i];
        totalLockCnt    += lockCnt[i];
        totalUnlockCnt  += unlockCnt[i];
        totalBarrierCnt += barrierCnt[i];
    }
    uint64_t totalMemCnt = totalLrCnt + totalLwCnt + totalRrCnt + totalRwCnt;

    TraceFile << "--- TOTAL COUNTS ---" << endl;
    TraceFile << "Instruction Count = " << totalInstCnt << endl;
    TraceFile << "Memory Count = " << totalMemCnt << endl;
    TraceFile << "Local Read Count = " << totalLrCnt << endl;
    TraceFile << "Local Write Count = " << totalLwCnt << endl;
    TraceFile << "Remote Read Count = " << totalRrCnt << endl;
    TraceFile << "Remote Write Count = " << totalRwCnt << endl;
    TraceFile << "Lock Count = " << totalLockCnt << endl;
    TraceFile << "Unlock Count = " << totalUnlockCnt << endl;
    TraceFile << "Barrier Count = " << totalBarrierCnt << endl;

    TraceFile << "--- AVERAGE COUNTS ---" << endl;
    TraceFile << "Instruction Count = " << totalInstCnt / THREAD_COUNT << endl;
    TraceFile << "Memory Count = " << totalMemCnt / THREAD_COUNT << endl;
    TraceFile << "Local Read Count = " << totalLrCnt / THREAD_COUNT << endl;
    TraceFile << "Local Write Count = " << totalLwCnt / THREAD_COUNT << endl;
    TraceFile << "Remote Read Count = " << totalRrCnt / THREAD_COUNT << endl;
    TraceFile << "Remote Write Count = " << totalRwCnt / THREAD_COUNT << endl;
    TraceFile << "Lock Count = " << totalLockCnt / THREAD_COUNT << endl;
    TraceFile << "Unlock Count = " << totalUnlockCnt / THREAD_COUNT << endl;
    TraceFile << "Barrier Count = " << totalBarrierCnt / THREAD_COUNT << endl;

    for (uint32_t i = 0; i <= THREAD_COUNT; i++) {
        TraceFile << "--- THREAD " << i << " COUNTS ---" << endl;
        TraceFile << "Instruction Count = " << instCnt[i] << endl;
        TraceFile << "Memory Count = " << lrCnt[i] + lwCnt[i] + rrCnt[i] + rwCnt[i] << endl;
        TraceFile << "Local Read Count = " << lrCnt[i] << endl;
        TraceFile << "Local Write Count = " << lwCnt[i] << endl;
        TraceFile << "Remote Read Count = " << rrCnt[i] << endl;
        TraceFile << "Remote Write Count = " << rwCnt[i] << endl;
        TraceFile << "Lock Count = " << lockCnt[i] << endl;
        TraceFile << "Unlock Count = " << unlockCnt[i] << endl;
        TraceFile << "Barrier Count = " << barrierCnt[i] << endl;
    }

    for (uint64_t i = 0; i <= THREAD_COUNT; ++i) {
        if (threadBufPos[i] > 0)
            TraceFiles[i].write(threadBufs[i], threadBufPos[i]);
        delete[] threadBufs[i];
    }
    
    TraceFile.close();
    for (uint64_t i = 0; i < THREAD_COUNT+1; i++)
        TraceFiles[i].close();
}

/* ===================================================================== */
/* Main                                                                  */
/* ===================================================================== */

int main(int argc, char* argv[])
{
    if (PIN_Init(argc, argv))
    {
        return Usage();
    }

    TraceFile.open(KnobOutputFile.Value().c_str());
    for (uint64_t i = 0; i < THREAD_COUNT+1; i++)
        TraceFiles[i].open(benchmark + "/" + std::to_string(i) + ".trace");

    for (uint64_t i = 0; i <= THREAD_COUNT; ++i)
        threadBufs[i] = new char[BUF_SIZE];

    INS_AddInstrumentFunction(Instruction, 0);
    IMG_AddInstrumentFunction(ImageLoad, 0);
    PIN_AddFiniFunction(Fini, 0);

    // Never returns
    PIN_StartProgram();

    return 0;
}

/* ===================================================================== */
/* eof */
/* ===================================================================== */

