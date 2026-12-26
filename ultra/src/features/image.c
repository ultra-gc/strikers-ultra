// Serves disc reads from an image on a card when boot.dol started the game from one (geckokit's iso.h): an SD card
// over SPI, or in Wii mode the Wii's SD slot or a USB drive through IOS. Reads finish before the call returns, except
// the music stream's: MusyX asks for those from its interrupt, where the card can't be read, so they wait until the
// file system next checks a block's status (every frame) or another read finishes a piece. The stream asks for its
// next part soon after, expecting the drive to have it by then, so long reads go in pieces.
// The first status check after a read says busy, as with the drive. The file system checks right after asking, and a
// callback run from there would read on before nlReadAsync moved the file position, as the music stream's headers do
// (StereoAudioStream::Warm).

#include "exi.h"
#define SPI_SD_LOCK(card) exi_take((card)->channel, (card)->device)
#define SPI_SD_UNLOCK(card) exi_give((card)->channel)
#include "spi_sd.h"
#include "iso.h"
#include "sdio.h"
#include "usb.h"
#include "wii.h"

#define IMAGE_WAITING 8                 // music stream reads that can wait at once
#define IMAGE_PIECE 0x4000              // bytes of a read before the waiting ones get their turn
#define IMAGE_RETRY 40500000u           // OSGetTick ticks in a second, the wait before retrying a failed read
#define DVD_CANCELED 10                 // DVD_STATE_CANCELED, for a read cancelled while it waited
#define DVD_RESULT_CANCELED -3

IsoRuns boot_iso STATE;                 // boot.dol's handoff (dol_patch.py)
static SpiCard image_card STATE;
static bool image_card_set STATE;
static unsigned char image_bounce[ISO_SECTOR] __attribute__((aligned(32))) STATE;
static DVDCommandBlock *image_waiting[IMAGE_WAITING] STATE;    // in the order they were asked for
static int image_waiting_count STATE;
static bool image_in_stream STATE;      // in MusyX's update of the music stream, from its interrupt
static DVDCommandBlock *image_fresh STATE;  // read, and its status not checked since

static bool image_on(void)
{
    const unsigned char storage = boot_iso.image.storage;
    return boot_iso.magic == ISO_MAGIC && boot_iso.count && boot_iso.count <= ISO_RUNS &&
           (storage == ISO_SPI || ((storage == ISO_SDIO || storage == ISO_USB) && wii_mode()));
}

static _Bool image_sectors(unsigned sector, unsigned count, unsigned char *to)
{
    return spi_sd_get(&image_card, sector, count, to);
}

// IOS reads go through the bounce buffer in MEM2, and a card that failed is opened again next time
static bool image_piece(unsigned char *to, unsigned size, unsigned offset)
{
    bool read;
    switch (boot_iso.image.storage)
    {
    case ISO_SDIO:
        read = sdio_open() && iso_read(&boot_iso, sdio_read, ISO_BOUNCE, ISO_BOUNCE_SIZE, 0, to, size, offset);
        if (!read)
        {
            sdio_close();
        }
        return read;
    case ISO_USB:
        read = usb_open() && iso_read(&boot_iso, usb_read, ISO_BOUNCE, ISO_BOUNCE_SIZE, 0, to, size, offset);
        if (!read)
        {
            usb_close();
        }
        return read;
    default:
        return iso_read(&boot_iso, image_sectors, image_bounce, ISO_SECTOR, 1, to, size, offset);
    }
}

static unsigned image_bytes(void)
{
    unsigned sectors = 0;
    for (unsigned i = 0; i < boot_iso.count; i++)
    {
        sectors += boot_iso.runs[i].count;
    }
    return sectors * ISO_SECTOR;
}

// Removes block from the waiting reads, false if it wasn't there. Interrupts are off since the stream adds to them
// from its interrupt.
static bool image_unwait(DVDCommandBlock *block)
{
    const int enabled = OSDisableInterrupts();
    int kept = 0;
    for (int i = 0; i < image_waiting_count; i++)
    {
        if (image_waiting[i] != block)
        {
            image_waiting[kept++] = image_waiting[i];
        }
    }
    const bool was = kept < image_waiting_count;
    image_waiting_count = kept;
    OSRestoreInterrupts(enabled);
    return was;
}

static void image_catch_up(void);

// A failed read is retried every second, since the game stops for good on a read error. A read outside the image
// fails, and so does every read once IOS stops answering.
static void image_read(DVDCommandBlock *block)
{
    // boot.dol left the card initialised, so it can run at full speed right away
    if (!image_card_set)
    {
        image_card = (SpiCard){boot_iso.image.channel, boot_iso.image.device, SPI_SD_FAST, boot_iso.image.blocks, 0, 0};
        image_card_set = 1;
    }
    const unsigned bytes = image_bytes(), offset = block->offset, size = block->length;
    const bool inside = offset <= bytes && size <= bytes - offset;
    bool read = inside;
    for (unsigned done = 0; read && done < size;)
    {
        const unsigned piece = size - done < IMAGE_PIECE ? size - done : IMAGE_PIECE;
        if (image_piece((unsigned char *)block->address + done, piece, offset + done))
        {
            done += piece;
            image_catch_up();
            continue;
        }
        read = !s_ios_lost;
        const unsigned start = OSGetTick();
        while (read && OSGetTick() - start < IMAGE_RETRY)
        {
        }
    }
    dvd_end(block, read);
}

// Runs the waiting music stream reads in order. The stream's block has no callback, so they can finish anywhere the
// card can be read
static void image_catch_up(void)
{
    while (image_waiting_count && !image_in_stream)
    {
        const int enabled = OSDisableInterrupts();
        DVDCommandBlock *block = image_waiting[0];
        image_unwait(block);
        OSRestoreInterrupts(enabled);
        image_read(block);
    }
}

ENTRY_HOOK(0x80247CC8, 0x7C0802A6, DVDReadAbsAsyncPrio, image_read_ex)  // mflr r0
int image_read_ex(DVDCommandBlock *block, void *to, int size, int offset, DVDCallback callback, int priority)
{
    if (!image_on())
    {
        return DVDReadAbsAsyncPrio(block, to, size, offset, callback, priority);
    }
    dvd_begin(block, to, size, offset, callback);
    if (!image_in_stream)
    {
        image_catch_up();
        image_read(block);
        image_fresh = block;
        return 1;
    }
    ULTRA_ASSERT(image_waiting_count < IMAGE_WAITING);
    if (image_waiting_count < IMAGE_WAITING)
    {
        image_waiting[image_waiting_count++] = block;
    }
    return 1;
}

// The file system checks its read's status every frame
ENTRY_HOOK(0x80248118, 0x7C0802A6, DVDGetCommandBlockStatus, image_status_ex)  // mflr r0
int image_status_ex(DVDCommandBlock *block)
{
    if (image_on() && block == image_fresh)
    {
        image_fresh = 0;
        return DVD_BUSY;
    }
    if (image_on())
    {
        image_catch_up();
    }
    return DVDGetCommandBlockStatus(block);
}

ENTRY_HOOK(0x80248270, 0x7C0802A6, DVDCancelAsync, image_cancel_ex)  // mflr r0
int image_cancel_ex(DVDCommandBlock *block, DVDCallback callback)
{
    if (!image_on())
    {
        return DVDCancelAsync(block, callback);
    }
    image_fresh = image_fresh == block ? 0 : image_fresh;
    // As the SDK cancels a read that waits: its own callback is told, then the canceller's
    if (image_unwait(block))
    {
        block->state = DVD_CANCELED;
        if (block->callback)
        {
            block->callback(DVD_RESULT_CANCELED, block);
        }
    }
    if (callback)
    {
        callback(0, block);
    }
    return 1;
}

// AudioStreamBuffer::_UpdateHandler, which MusyX calls from its interrupt for more of the music stream
ENTRY_HOOK(0x801C9468, 0x9421FFE0, AudioStreamBuffer___UpdateHandler, image_stream_ex)  // stwu r1,-0x20(r1)
unsigned long image_stream_ex(void *buffer, unsigned long samples, void *more, unsigned long more_samples,
                              unsigned long user)
{
    image_in_stream = 1;
    const unsigned long left = AudioStreamBuffer___UpdateHandler(buffer, samples, more, more_samples, user);
    image_in_stream = 0;
    return left;
}

// The drive is always ready, with no disc to put in
ENTRY_HOOK(0x80248164, 0x7C0802A6, DVDGetDriveStatus, image_drive_ex)  // mflr r0
int image_drive_ex(void)
{
    return image_on() ? 0 : DVDGetDriveStatus();
}

ENTRY_HOOK(0x802485C4, 0x7C0802A6, DVDCheckDisk, image_check_ex)  // mflr r0
int image_check_ex(void)
{
    return image_on() || DVDCheckDisk();
}
