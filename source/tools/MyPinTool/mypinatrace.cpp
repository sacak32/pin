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
#include <unordered_set>
using std::cerr;
using std::dec;
using std::endl;
using std::hex;
using std::ios;
using std::setw;
using std::string;

#define TEXT_VMA_BASE     0x2520
#define LOCK_OFFSET       (0x2480 - TEXT_VMA_BASE)
#define UNLOCK_OFFSET     (0x2350 - TEXT_VMA_BASE)
#define BARRIER_OFFSET    (0x6180 - TEXT_VMA_BASE)


/* ===================================================================== */
/* Global Variables */
/* ===================================================================== */

const uint64_t THREAD_COUNT = 16;
const uint64_t TOTAL_INSTRUCTIONS = 1000000000;

bool roi_enabled = true;
volatile bool stopTracing = false;

std::string benchmark = "streamcluster";
std::ofstream OutputFile;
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

std::vector<std::unordered_set<uintptr_t>> lockSets(THREAD_COUNT+1);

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
    return (address >= 0x555555572ec0 && address <= 0x5555555732bf) ||
(address >= 0x555555572ec0 && address <= 0x5555555732bf) ||
(address >= 0x5555555732d0 && address <= 0x5555555736cf) ||
(address >= 0x5555555732d0 && address <= 0x5555555736cf) ||
(address >= 0x5555555736e0 && address <= 0x5555555736ef) ||
(address >= 0x7ffff79c3010 && address <= 0x7ffff7a4300f) ||
(address >= 0x555555573700 && address <= 0x555555592aff) ||
(address >= 0x7ffff7984010 && address <= 0x7ffff79c280f) ||
(address >= 0x555555592b10 && address <= 0x5555555b2b0f) ||
(address >= 0x5555555b2b20 && address <= 0x5555555ba81f) ||
(address >= 0x5555555ba830 && address <= 0x5555555bb82f) ||
(address >= 0x5555555bb840 && address <= 0x5555555bc83f) ||
(address >= 0x5555555bc850 && address <= 0x5555555c084f) ||
(address >= 0x5555555c0860 && address <= 0x5555555c08df) ||
(address >= 0x5555555c0860 && address <= 0x5555555c08d8) ||
(address >= 0x5555555c08f0 && address <= 0x5555555c0bef) ||
(address >= 0x5555555c08f0 && address <= 0x5555555c0bc0) ||
(address >= 0x7ffff0000b70 && address <= 0x7ffff0000bef) ||
(address >= 0x7ffff0000c00 && address <= 0x7ffff0000c7f) ||
(address >= 0x7ffff0000c00 && address <= 0x7ffff0000c7f) ||
(address >= 0x7ffff0000c00 && address <= 0x7ffff0000c7f) ||
(address >= 0x7ffff0000c00 && address <= 0x7ffff0000c7f) ||
(address >= 0x7ffff0000c00 && address <= 0x7ffff0000c7f) ||
(address >= 0x7ffff0000c90 && address <= 0x7ffff0000da3) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0004daf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0001a6f) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000db0 && address <= 0x7ffff0000fcf) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000141f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000163f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x7ffff0000fe0 && address <= 0x7ffff000185f) ||
(address >= 0x5555555c1f00 && address <= 0x5555555c2eff) ||
(address >= 0x5555555c1450 && address <= 0x5555555c244f) ||
(address >= 0x5555555c1470 && address <= 0x5555555c147c) ||
(address >= 0x5555555c1490 && address <= 0x5555555c14c3) ||
(address >= 0x5555555c0860 && address <= 0x5555555c08df) ||
(address >= 0x5555555c0860 && address <= 0x5555555c08d8) ||
(address >= 0x5555555c08f0 && address <= 0x5555555c0bef) ||
(address >= 0x5555555c08f0 && address <= 0x5555555c0bc0) ||
(address >= 0x7ffff0000b70 && address <= 0x7ffff0000bef) ||
(address >= 0x5555555baa10 && address <= 0x5555555baa43);
}

static VOID CheckFinish() {
    if (!stopTracing && (totalInstCnt >= TOTAL_INSTRUCTIONS)) {
        stopTracing = true;
        PIN_ExitApplication(0);  // Clean exit
    }
}

// Called before pthread_mutex_lock
static VOID RecordLock(ADDRINT ip, ADDRINT addr, THREADID threadId) {
    if (stopTracing) return;

    // Check if the address is locked
    uintptr_t address = (uintptr_t)addr;
    if (lockSets[threadId].find(address) != lockSets[threadId].end()) {
        OutputFile << "Address " << address << " is already locked, skipping lock." << endl;
        return;
    }

    // Add to lock set
    lockSets[threadId].insert(address);

    // Print trace
    TraceFiles[threadId] << "0 L " << address << " R" << endl;

    // Increment Counters
    lockCnt[threadId]++;
}

// Called before pthread_mutex_unlock
static VOID RecordUnlock(ADDRINT ip, ADDRINT addr, THREADID threadId) {
    if (stopTracing) return;

    // Check if the address is locked
    uintptr_t address = (uintptr_t)addr;
    if (lockSets[threadId].find(address) == lockSets[threadId].end()) {
        //OutputFile << "Address " << address << " is not locked, skipping unlock." << endl;
        return;
    }

    // Erase from lock set
    lockSets[threadId].erase(address);

    // Print trace
    TraceFiles[threadId] << "0 U " << address << " R" << endl;

    // Increment Counters
    unlockCnt[threadId]++;
}

// Called before pthread_mutex_unlock
static VOID RecordBarrier(ADDRINT ip, ADDRINT addr, THREADID threadId) {
    if (stopTracing) return;

    // Print trace
	uintptr_t address = (uintptr_t)addr;
    TraceFiles[threadId] << "0 B " << address << " R" << endl;

    // Increment Counters
    barrierCnt[threadId]++;
}

static VOID RecordMem(VOID* ip, VOID* addr, THREADID threadId, CHAR op) {
    if (stopTracing) return;

    // Print trace
	uintptr_t address = (uintptr_t)addr;
    uintptr_t finalAddr = isGlobal(address) ? address + 68719476736 : address;
	char type = isGlobal(address) ? 'R' : 'L';
    TraceFiles[threadId] << cycles[threadId] << " " << op << " " << finalAddr << " " << type << endl;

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

    // Increment counters
    totalInstCnt++;
    instCnt[threadId]++;
    cycles[threadId]++;

    // Check Finish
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
    // Print Stats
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

    OutputFile << "--- TOTAL COUNTS ---" << endl;
    OutputFile << "Instruction Count = " << totalInstCnt << endl;
    OutputFile << "Memory Count = " << totalMemCnt << endl;
    OutputFile << "Local Read Count = " << totalLrCnt << endl;
    OutputFile << "Local Write Count = " << totalLwCnt << endl;
    OutputFile << "Remote Read Count = " << totalRrCnt << endl;
    OutputFile << "Remote Write Count = " << totalRwCnt << endl;
    OutputFile << "Lock Count = " << totalLockCnt << endl;
    OutputFile << "Unlock Count = " << totalUnlockCnt << endl;
    OutputFile << "Barrier Count = " << totalBarrierCnt << endl;

    OutputFile << "--- AVERAGE COUNTS ---" << endl;
    OutputFile << "Instruction Count = " << totalInstCnt / THREAD_COUNT << endl;
    OutputFile << "Memory Count = " << totalMemCnt / THREAD_COUNT << endl;
    OutputFile << "Local Read Count = " << totalLrCnt / THREAD_COUNT << endl;
    OutputFile << "Local Write Count = " << totalLwCnt / THREAD_COUNT << endl;
    OutputFile << "Remote Read Count = " << totalRrCnt / THREAD_COUNT << endl;
    OutputFile << "Remote Write Count = " << totalRwCnt / THREAD_COUNT << endl;
    OutputFile << "Lock Count = " << totalLockCnt / THREAD_COUNT << endl;
    OutputFile << "Unlock Count = " << totalUnlockCnt / THREAD_COUNT << endl;
    OutputFile << "Barrier Count = " << totalBarrierCnt / THREAD_COUNT << endl;

    for (uint32_t i = 0; i <= THREAD_COUNT; i++) {
        OutputFile << "--- THREAD " << i << " COUNTS ---" << endl;
        OutputFile << "Instruction Count = " << instCnt[i] << endl;
        OutputFile << "Memory Count = " << lrCnt[i] + lwCnt[i] + rrCnt[i] + rwCnt[i] << endl;
        OutputFile << "Local Read Count = " << lrCnt[i] << endl;
        OutputFile << "Local Write Count = " << lwCnt[i] << endl;
        OutputFile << "Remote Read Count = " << rrCnt[i] << endl;
        OutputFile << "Remote Write Count = " << rwCnt[i] << endl;
        OutputFile << "Lock Count = " << lockCnt[i] << endl;
        OutputFile << "Unlock Count = " << unlockCnt[i] << endl;
        OutputFile << "Barrier Count = " << barrierCnt[i] << endl;
    }

    // Lock Check
    for (uint64_t i = 0; i <= THREAD_COUNT; i++) {
        if (!lockSets[i].empty()) {
            OutputFile << "The following addresses in thread " << i << " are still locked:" << endl;
            for (uintptr_t address : lockSets[i]) {
                OutputFile << address << endl;
                TraceFiles[i] << "0 U " << address << " R" << endl;
            }
        }
    }

    // Barrier Check
    uint64_t max = *std::max_element(std::begin(barrierCnt), std::end(barrierCnt));
    uint64_t min = *std::min_element(std::begin(barrierCnt), std::end(barrierCnt));
    if (min != max) { 
        OutputFile << "Barriers per thread are not equal:" << endl;
        for (uint64_t i = 0; i <= THREAD_COUNT; ++i)
            OutputFile << barrierCnt[i] << " ";
        OutputFile << endl;
        
        for (uint64_t i = 0; i <= THREAD_COUNT; ++i) {
            while (barrierCnt[i] != max) {
                TraceFiles[i] << "0 B 0 R" << endl;
                barrierCnt[i]++;
            }
        }
    }

    // Close files
    OutputFile.close();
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

    // Open files
    OutputFile.open(KnobOutputFile.Value().c_str());
    for (uint64_t i = 0; i < THREAD_COUNT+1; i++)
        TraceFiles[i].open(benchmark + "/" + std::to_string(i) + ".trace");
    
    // Add Functions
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

