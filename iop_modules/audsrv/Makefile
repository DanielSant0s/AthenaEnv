# audsrv from ps2sdk (iop/sound/audsrv, LGPL v2), with an ADPCM SPU2 RAM
# allocator that reuses freed space. See adpcm.c.
IOP_BIN  = audsrv.irx
IOP_OBJS = audsrv.o upsamplers.o hw.o rpc_server.o rpc_client.o common.o cdrom.o imports.o exports.o adpcm.o

IOP_INCS += -Iinclude

all: $(IOP_BIN)

clean:
	rm -f -r $(IOP_OBJS) $(IOP_BIN)

include $(PS2SDK)/Defs.make
include $(PS2SDK)/samples/Makefile.pref
include $(PS2SDK)/samples/Makefile.iopglobal
