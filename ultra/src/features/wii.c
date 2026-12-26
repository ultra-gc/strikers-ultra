// Wii mode, when boot.dol starts the game from the Homebrew Channel. A Wii has no ARAM, so the game's ARAM lives in
// MEM2 (geckokit's wii_game.h) and the CPU copies every transfer before the call returns. Strikers uses absolute ARAM
// addresses (its virtual memory starts at 0x700000, nlMemory.cpp), so each one gets MEM2's bit. ARGetBaseAddress is
// left alone since the audio subtracts it from a size (plataudio.cpp). IOS is polled from the caller, as Strikers has
// no threads to sleep on.

#include "sdio.h"
#include "usb.h"
#include "wii_game.h"

#define WII_BLOCKS 8                    // sizes of ARAlloc's blocks, kept for ARFree as the SDK does
#define WII_TO_ARAM 0                   // ARAM_DIR_MRAM_TO_ARAM, for ARStartDMA and ARQPostRequest
#define WII_RESET_SEEN 4050000u         // OSGetTick in 100 ms

typedef struct ArqRequest ArqRequest;
typedef void (*ArqDone)(ArqRequest *request);
struct ArqRequest                       // ARQRequest
{
    ArqRequest *next;
    unsigned int owner, type, priority, source, dest, length;
    ArqDone done;
};
void ARQPostRequest(ArqRequest *request, unsigned int owner, unsigned int type, unsigned int priority,
                    unsigned int source, unsigned int dest, unsigned int length, ArqDone done);

static unsigned int wii_aram_free STATE;    // the next block, from ARAM_MEM2 + ARAM_SYSTEM
static unsigned int wii_blocks[WII_BLOCKS] STATE;
static int wii_block_count STATE;

static unsigned int wii_aram(unsigned int address)
{
    return ARAM_MEM2 | (address & 0x0FFFFFFF);
}

// A transfer between main memory and ARAM, in the direction the SDK names
static void wii_transfer(unsigned int type, unsigned int main, unsigned int aram, unsigned int length)
{
    if (type == WII_TO_ARAM)
    {
        aram_copy(main, wii_aram(aram), length);
    }
    else
    {
        aram_copy(wii_aram(aram), main, length);
    }
}

ENTRY_HOOK(0x8023BA70, 0x7C0802A6, ARInit, wii_aram_init_ex)  // mflr r0
unsigned int wii_aram_init_ex(unsigned int *blocks, unsigned int count)
{
    if (!wii_mode())
    {
        return ARInit(blocks, count);
    }
    ULTRA_EVENT("wii mode", 1);
    wii_aram_free = ARAM_MEM2 + ARAM_SYSTEM;
    wii_block_count = 0;
    return ARAM_SYSTEM;
}

ENTRY_HOOK(0x8023B994, 0x7C0802A6, ARAlloc, wii_aram_alloc_ex)  // mflr r0
unsigned int wii_aram_alloc_ex(unsigned int size)
{
    if (!wii_mode())
    {
        return ARAlloc(size);
    }
    ULTRA_ASSERT(wii_block_count < WII_BLOCKS);
    const unsigned int block = wii_aram_free;
    wii_aram_free += size;
    wii_blocks[wii_block_count++] = size;
    return block;
}

// Gives back the last block, and its size in length
ENTRY_HOOK(0x8023B9FC, 0x7C0802A6, ARFree, wii_aram_free_ex)  // mflr r0
unsigned int wii_aram_free_ex(unsigned int *length)
{
    if (!wii_mode())
    {
        return ARFree(length);
    }
    ULTRA_ASSERT(wii_block_count > 0);
    const unsigned int size = wii_block_count > 0 ? wii_blocks[--wii_block_count] : 0;
    wii_aram_free -= size;
    if (length)
    {
        *length = size;
    }
    return wii_aram_free;
}

ENTRY_HOOK(0x8023BB48, 0x806DB4EC, ARGetSize, wii_aram_size_ex)  // lwz r3,-0x4B14(r13)
unsigned int wii_aram_size_ex(void)
{
    return wii_mode() ? ARAM_SIZE : ARGetSize();
}

ENTRY_HOOK(0x8023D5BC, 0x7C0802A6, ARQInit, wii_queue_init_ex)  // mflr r0
void wii_queue_init_ex(void)
{
    if (!wii_mode())
    {
        ARQInit();
    }
}

// Used for the virtual memory's pages. It waits on ARGetDMAStatus, which stays 0 since no DMA was started
ENTRY_HOOK(0x8023B8A4, 0x7C0802A6, ARStartDMA, wii_dma_ex)  // mflr r0
void wii_dma_ex(unsigned int type, unsigned int main, unsigned int aram, unsigned int length)
{
    if (!wii_mode())
    {
        ARStartDMA(type, main, aram, length);
        return;
    }
    wii_transfer(type, main, aram, length);
}

// Used for the audio's samples and streams
ENTRY_HOOK(0x8023D638, 0x7C0802A6, ARQPostRequest, wii_request_ex)  // mflr r0
void wii_request_ex(ArqRequest *request, unsigned int owner, unsigned int type, unsigned int priority,
                    unsigned int source, unsigned int dest, unsigned int length, ArqDone done)
{
    if (!wii_mode())
    {
        ARQPostRequest(request, owner, type, priority, source, dest, length, done);
        return;
    }
    *request = (ArqRequest){0, owner, type, priority, source, dest, length, done};
    if (type == WII_TO_ARAM)
    {
        wii_transfer(type, source, dest, length);
    }
    else
    {
        wii_transfer(type, dest, source, length);
    }
    if (done)
    {
        done(request);
    }
}

// The memory card unlock's DSP code keeps its data at ARAM 0
ENTRY_HOOK(0x8023FBC4, 0x7C0802A6, CARDInitCallback, wii_card_unlock_ex)  // mflr r0
void wii_card_unlock_ex(void *task)
{
    if (wii_mode())
    {
        aram_card_unlock(task);
    }
    CARDInitCallback(task);
}

// The game's reset, from RESET or B, X and START held (ResetTask.cpp): a GameCube hot reset doesn't work in Wii mode,
// so it goes back to the Homebrew Channel, or else restarts the Wii
ENTRY_HOOK(0x80257994, 0x7C0802A6, OSResetSystem, wii_reset_ex)  // mflr r0
void wii_reset_ex(int reset, unsigned int code, bool menu)
{
    ULTRA_EVENT("reset", wii_mode());
#ifdef GECKOKIT_DEBUG
    // 100 ms so the test sees the event before Dolphin's reset stub stops the game
    for (const unsigned start = OSGetTick(); OSGetTick() - start < WII_RESET_SEEN;)
    {
    }
#endif
    if (wii_mode())
    {
        wii_leave();
    }
    OSResetSystem(reset, code, menu);
}

// The drive takes physical addresses in Wii mode
typedef void (*DVDLowCallback)(unsigned int interrupt);
void DVDLow__Read(void *to, int size, int offset, DVDLowCallback done);
int DVDLowReadDiskID(void *id, DVDLowCallback done);
int DVDLowInquiry(void *info, DVDLowCallback done);

ENTRY_HOOK(0x8024516C, 0x7C0802A6, DVDLow__Read, wii_drive_read_ex)  // mflr r0
void wii_drive_read_ex(void *to, int size, int offset, DVDLowCallback done)
{
    DVDLow__Read(dvd_physical(to), size, offset, done);
}

ENTRY_HOOK(0x80245654, 0x7C0802A6, DVDLowReadDiskID, wii_drive_id_ex)  // mflr r0
int wii_drive_id_ex(void *id, DVDLowCallback done)
{
    return DVDLowReadDiskID(dvd_physical(id), done);
}

ENTRY_HOOK(0x80245810, 0x7C0802A6, DVDLowInquiry, wii_drive_inquiry_ex)  // mflr r0
int wii_drive_inquiry_ex(void *info, DVDLowCallback done)
{
    return DVDLowInquiry(dvd_physical(info), done);
}
