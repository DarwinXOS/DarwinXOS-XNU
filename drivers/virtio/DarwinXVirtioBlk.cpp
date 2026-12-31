// Polled driver for QEMU's virtio-blk disk (legacy PCI interface, bus 0).
#define TARGET_OS_OSX 1
#include <IOKit/IOLib.h>
#include <IOKit/IOLocks.h>
#include <IOKit/IOBufferMemoryDescriptor.h>
#include <IOKit/storage/IOBlockStorageDevice.h>
#include <architecture/i386/pio.h>

extern "C" void kprintf(const char *fmt, ...);

enum { kQueuePFN = 8, kQueueSize = 12, kQueueSelect = 14, kNotify = 16, kStatus = 18, kCapacity = 20 };
enum { kBounce = 65536 };

struct VDesc { uint64_t addr; uint32_t len; uint16_t flags, next; };
struct VReq  { uint32_t type, reserved; uint64_t sector; uint8_t status; };

class DarwinXVirtioBlk : public IOBlockStorageDevice
{
    OSDeclareDefaultStructors(DarwinXVirtioBlk)
    uint16_t io, qsize, seen;
    uint64_t sectors;
    bool readOnly;
    IOLock *lock;
    IOBufferMemoryDescriptor *ringMem, *reqMem, *dataMem;
    VDesc *desc;
    volatile uint16_t *avail, *used;
    VReq *req;
    uint64_t reqPhys, dataPhys;

    IOBufferMemoryDescriptor *dmaAlloc(size_t size, uint64_t *phys);
    bool setup(void);
    bool transfer(bool write, uint64_t sector, uint32_t bytes);

public:
    bool start(IOService *provider) override;
    IOReturn doAsyncReadWrite(IOMemoryDescriptor *buffer, UInt64 block, UInt64 nblks,
        IOStorageAttributes *attributes, IOStorageCompletion *completion) override;
    IOReturn doEjectMedia(void) override { return kIOReturnUnsupported; }
    IOReturn doFormatMedia(UInt64) override { return kIOReturnUnsupported; }
    UInt32 doGetFormatCapacities(UInt64 *c, UInt32 max) const override {
        if (c && max) c[0] = sectors * 512;
        return 1;
    }
    char *getVendorString(void) override { return (char *)"QEMU"; }
    char *getProductString(void) override { return (char *)"VirtIO Disk"; }
    char *getRevisionString(void) override { return (char *)"1"; }
    char *getAdditionalDeviceInfoString(void) override { return (char *)""; }
    IOReturn reportBlockSize(UInt64 *v) override { *v = 512; return kIOReturnSuccess; }
    IOReturn reportEjectability(bool *v) override { *v = false; return kIOReturnSuccess; }
    IOReturn reportMaxValidBlock(UInt64 *v) override { *v = sectors - 1; return kIOReturnSuccess; }
    IOReturn reportMediaState(bool *present, bool *changed) override {
        *present = true;
        if (changed) *changed = true;
        return kIOReturnSuccess;
    }
    IOReturn reportRemovability(bool *v) override { *v = false; return kIOReturnSuccess; }
    IOReturn reportWriteProtection(bool *v) override { *v = readOnly; return kIOReturnSuccess; }
};

OSDefineMetaClassAndStructors(DarwinXVirtioBlk, IOBlockStorageDevice)

IOBufferMemoryDescriptor *DarwinXVirtioBlk::dmaAlloc(size_t size, uint64_t *phys)
{
    IOBufferMemoryDescriptor *m = IOBufferMemoryDescriptor::inTaskWithPhysicalMask(
        kernel_task, kIOMemoryPhysicallyContiguous, size, 0x00000000FFFFF000ULL);
    if (!m) return NULL;
    IOByteCount len = 0;
    bzero(m->getBytesNoCopy(), size);
    *phys = m->getPhysicalSegment(0, &len, kIOMemoryMapperNone);
    return *phys ? m : NULL;
}

bool DarwinXVirtioBlk::setup(void)
{
    uint32_t cfg = 0;
    int slot;
    for (slot = 0; slot < 32; slot++) {
        cfg = 0x80000000u | (slot << 11);
        outl(0xCF8, cfg);
        if (inl(0xCFC) == 0x10011AF4u) break;   // virtio block device
    }
    if (slot == 32) return false;
    outl(0xCF8, cfg | 0x10);
    uint32_t bar = inl(0xCFC);
    if (!(bar & 1)) return false;               // legacy interface needs an I/O BAR
    io = bar & ~3u;
    outl(0xCF8, cfg | 0x04);
    outl(0xCFC, (inl(0xCFC) & 0xFFFF) | 0x5);   // I/O access and bus mastering

    outb(io + kStatus, 0);
    outb(io + kStatus, 1 | 2);
    readOnly = (inl(io) >> 5) & 1;
    outl(io + 4, 0);                            // no optional features
    outw(io + kQueueSelect, 0);
    qsize = inw(io + kQueueSize);
    if (qsize < 3) return false;

    size_t availOff = 16u * qsize;
    size_t usedOff = (availOff + 6 + 2u * qsize + 4095) & ~4095ul;
    size_t total = (usedOff + 6 + 8u * qsize + 4095) & ~4095ul;
    uint64_t ringPhys = 0;
    ringMem = dmaAlloc(total, &ringPhys);
    reqMem = dmaAlloc(4096, &reqPhys);
    dataMem = dmaAlloc(kBounce, &dataPhys);
    if (!ringMem || !reqMem || !dataMem) return false;

    uint8_t *ring = (uint8_t *)ringMem->getBytesNoCopy();
    desc = (VDesc *)ring;
    avail = (volatile uint16_t *)(ring + availOff);
    used = (volatile uint16_t *)(ring + usedOff);
    req = (VReq *)reqMem->getBytesNoCopy();
    seen = 0;
    avail[0] = 1;                               // no interrupts, we poll
    outl(io + kQueuePFN, (uint32_t)(ringPhys >> 12));
    outb(io + kStatus, 1 | 2 | 4);
    sectors = inl(io + kCapacity) | ((uint64_t)inl(io + kCapacity + 4) << 32);
    return sectors != 0;
}

bool DarwinXVirtioBlk::transfer(bool write, uint64_t sector, uint32_t bytes)
{
    req->type = write ? 1 : 0;
    req->reserved = 0;
    req->sector = sector;
    req->status = 0xFF;
    desc[0] = { reqPhys, 16, 1, 1 };
    desc[1] = { dataPhys, bytes, (uint16_t)(write ? 1 : 3), 2 };
    desc[2] = { reqPhys + __offsetof(VReq, status), 1, 2, 0 };

    uint16_t idx = avail[1];
    avail[2 + idx % qsize] = 0;
    __sync_synchronize();
    avail[1] = idx + 1;
    __sync_synchronize();
    outw(io + kNotify, 0);

    for (int i = 0; i < 5000000; i++) {
        if (used[1] != seen) {
            seen = used[1];
            __sync_synchronize();
            return req->status == 0;
        }
        IODelay(1);
    }
    return false;
}

bool DarwinXVirtioBlk::start(IOService *provider)
{
    if (!IOBlockStorageDevice::start(provider)) return false;
    lock = IOLockAlloc();
    if (!lock || !setup()) return false;
    kprintf("DARWINX virtio disk: %llu sectors\n", sectors);
    registerService();
    return true;
}

IOReturn DarwinXVirtioBlk::doAsyncReadWrite(IOMemoryDescriptor *buffer, UInt64 block, UInt64 nblks,
    IOStorageAttributes *, IOStorageCompletion *completion)
{
    bool write = buffer->getDirection() == kIODirectionOut;
    if (block >= sectors || nblks > sectors - block) return kIOReturnBadArgument;
    if (write && readOnly) return kIOReturnNotWritable;

    IOReturn result = kIOReturnSuccess;
    uint64_t done = 0, total = nblks * 512;
    uint8_t *bounce = (uint8_t *)dataMem->getBytesNoCopy();
    IOLockLock(lock);
    while (done < total) {
        uint32_t n = (uint32_t)(total - done > kBounce ? kBounce : total - done);
        if (write) buffer->readBytes(done, bounce, n);
        if (!transfer(write, block + done / 512, n)) {
            result = kIOReturnIOError;
            break;
        }
        if (!write) buffer->writeBytes(done, bounce, n);
        done += n;
    }
    IOLockUnlock(lock);
    IOStorage::complete(completion, result, done);
    return kIOReturnSuccess;
}
