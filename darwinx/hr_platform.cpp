
/* DARWINX - our first platform driver (version 1).
 * It only tells XNU "this computer is handled". No PCI, disk or keyboard yet. */
class DarwinXPlatform : public IOPlatformExpert {
	OSDeclareDefaultStructors(DarwinXPlatform);

public:
	bool start(IOService * provider) APPLE_KEXT_OVERRIDE;
};

OSDefineMetaClassAndStructors(DarwinXPlatform, IOPlatformExpert);

bool
DarwinXPlatform::start(IOService * provider)
{
	if (!IOPlatformExpert::start(provider)) {
		return false;
	}
	ml_set_max_cpus(1);     /* one CPU for now; XNU waits until it knows this */
	printf("DARWINX: DarwinXPlatform started\n");
	registerService();
	return true;
}
