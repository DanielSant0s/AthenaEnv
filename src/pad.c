#include <kernel.h>
#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
#include <time.h>
#include <delaythread.h>

#include <dbgprintf.h>

#include <pad.h>

static char pad0Buf[256] __attribute__((aligned(64)));
static char pad1Buf[256] __attribute__((aligned(64)));

static char actAlign[6];
static int actuators;

int port, slot;

static int last_pad_state[2] = {PAD_STATE_DISCONN, PAD_STATE_DISCONN};

int waitPadReady(int port, int slot)
{
    int state;
    int lastState;
    char stateString[16];
    int timeout = 0;

    state = padGetState(port, slot);
    lastState = -1;
    while((state != PAD_STATE_STABLE) && (state != PAD_STATE_FINDCTP1) && (state != PAD_STATE_DISCONN)) {
        if (state != lastState) {
            padStateInt2String(state, stateString);
            dbgprintf("Please wait, pad(%d,%d) is in state %s\n",
                       port, slot, stateString);
        }
        lastState = state;
        DelayThread(1000); // give the pad real time to leave EXECCMD; padGetState() alone doesn't block for it
        state=padGetState(port, slot);
        timeout++;
        if(timeout > 1000) {
            dbgprintf("Pad timeout, continuing anyway\n");
            return -1;
        }
    }
    // Were the pad ever 'out of sync'?
    if (lastState != -1) {
        dbgprintf("Pad OK!\n");
    }
    return 0;
}


/*
 * Pad configuration (DualShock mode, pressure buttons, actuators) as a state
 * machine. Each command makes the pad go busy for a few frames; waiting for it
 * inline (the old initializePad) froze the game loop for up to seconds when a
 * pad was plugged in mid-game. padConfigService() issues at most one command
 * per call and returns at once, so the per-frame pad update can drive it.
 */
enum {
    PADCFG_START = 0,   /* detect modes, request DualShock mode */
    PADCFG_PRESS,       /* enter pressure mode */
    PADCFG_ACT,         /* set actuator alignment */
    PADCFG_FINISH,      /* wait for the last command */
    PADCFG_DONE,
};

/* Same budget the blocking waitPadReady had (1000 x 1 ms) for one step. */
#define PADCFG_STEP_TIMEOUT (CLOCKS_PER_SEC)

static int pad_cfg_step[2] = {PADCFG_START, PADCFG_START};
static clock_t pad_cfg_since[2] = {0, 0};

/* 1 = ready for the next command, 0 = busy, -1 = disconnected */
static int padCommandReady(int port, int slot)
{
    int state = padGetState(port, slot);

    if (state == PAD_STATE_DISCONN)
        return -1;
    if (state != PAD_STATE_STABLE && state != PAD_STATE_FINDCTP1)
        return 0;
    return padGetReqState(port, slot) != PAD_RSTAT_BUSY;
}

static int padHasDualShockMode(int port, int slot)
{
    int modes = padInfoMode(port, slot, PAD_MODETABLE, -1);

    dbgprintf("pad(%d): %d modes, current %d\n", port, modes,
              padInfoMode(port, slot, PAD_MODECURID, 0));

    for (int i = 0; i < modes; i++) {
        if (padInfoMode(port, slot, PAD_MODETABLE, i) == PAD_TYPE_DUALSHOCK)
            return padInfoMode(port, slot, PAD_MODECUREXID, 0) != 0;
    }
    return 0;
}

/* Advances the configuration of a port by at most one command. Returns 1 once
 * the pad is configured, 0 while it is busy or disconnected. A disconnect
 * starts it over, so a pad plugged in again is configured again. */
int padConfigService(int port, int slot)
{
    int ready = padCommandReady(port, slot);

    if (ready < 0) {
        pad_cfg_step[port] = PADCFG_START;
        pad_cfg_since[port] = 0;
        return 0;
    }

    if (pad_cfg_step[port] == PADCFG_DONE)
        return 1;

    if (!ready) {
        clock_t now = clock();
        if (pad_cfg_since[port] == 0) {
            pad_cfg_since[port] = now;
        } else if (now - pad_cfg_since[port] > PADCFG_STEP_TIMEOUT) {
            dbgprintf("pad(%d): configuration timed out, using it as is\n", port);
            pad_cfg_step[port] = PADCFG_DONE;
            return 1;
        }
        return 0;
    }
    pad_cfg_since[port] = 0;

    switch (pad_cfg_step[port]) {
    case PADCFG_START:
        if (!padHasDualShockMode(port, slot)) {
            dbgprintf("pad(%d): digital or no DualShock mode\n", port);
            pad_cfg_step[port] = PADCFG_DONE;
            break;
        }
        /* MMODE_LOCK: the player can't switch modes with the Analog button */
        padSetMainMode(port, slot, PAD_MMODE_DUALSHOCK, PAD_MMODE_LOCK);
        pad_cfg_step[port] = PADCFG_PRESS;
        break;

    case PADCFG_PRESS:
        dbgprintf("pad(%d): infoPressMode %d\n", port, padInfoPressMode(port, slot));
        padEnterPressMode(port, slot);
        pad_cfg_step[port] = PADCFG_ACT;
        break;

    case PADCFG_ACT:
        actuators = padInfoAct(port, slot, -1, 0);
        dbgprintf("pad(%d): %d actuators\n", port, actuators);
        if (actuators != 0) {
            actAlign[0] = 0;   // Enable small engine
            actAlign[1] = 1;   // Enable big engine
            actAlign[2] = 0xff;
            actAlign[3] = 0xff;
            actAlign[4] = 0xff;
            actAlign[5] = 0xff;
            padSetActAlign(port, slot, actAlign);
            pad_cfg_step[port] = PADCFG_FINISH;
        } else {
            pad_cfg_step[port] = PADCFG_DONE;
        }
        break;

    case PADCFG_FINISH:
        pad_cfg_step[port] = PADCFG_DONE;
        break;
    }

    return pad_cfg_step[port] == PADCFG_DONE;
}

/*
 * padConfigFinish(): blocks until the configuration in progress is done.
 * Returns 0 when no pad answers on the port. For boot, and for calls that
 * must not race the state machine (Pads.setMode).
 */
int padConfigFinish(int port, int slot)
{
    for (;;) {
        if (padConfigService(port, slot))
            return 1;
        if (padGetState(port, slot) == PAD_STATE_DISCONN)
            return 0;
        DelayThread(1000);
    }
}

/*
 * initializePad(): configures the pad from scratch, blocking. Returns 0 when
 * no pad answers on the port; padConfigService() picks it up when one is
 * plugged.
 */
int initializePad(int port, int slot)
{
    pad_cfg_step[port] = PADCFG_START;
    pad_cfg_since[port] = 0;
    return padConfigFinish(port, slot);
}

void checkPadReconnection(int port, int slot)
{
    last_pad_state[port] = padGetState(port, slot);
    padConfigService(port, slot);
}

struct padButtonStatus readPad(int port, int slot)
{
    struct padButtonStatus buttons;
    int ret;
    
    checkPadReconnection(port, slot);

    do {
    	ret = padGetState(port, slot);
    } while((ret != PAD_STATE_STABLE) && (ret != PAD_STATE_FINDCTP1));  

    ret = padRead(port, slot, &buttons);      

    return buttons;

}

int isButtonPressed(u32 button)
{
   int ret;
   u32 paddata;
   
   struct padButtonStatus padbuttons;
   
   checkPadReconnection(0, 0);
   
   while (((ret=padGetState(0, 0)) != PAD_STATE_STABLE)&&(ret!=PAD_STATE_FINDCTP1)&&(ret != PAD_STATE_DISCONN)); // more error check ?
   if (padRead(0, 0, &padbuttons) != 0)
   {
    	paddata = 0xffff ^ padbuttons.btns;
     	if(paddata & button)
            return 1;
   }
   return 0;

}

void pad_init()
{
    int ret;

    padInit(0);

    port = 0; // 0 -> Connector 1, 1 -> Connector 2
    slot = 0; // Always zero if not using multitap

    dbgprintf("PortMax: %d\n", padGetPortMax());
    dbgprintf("SlotMax: %d\n", padGetSlotMax(port));

    if((ret = padPortOpen(0, 0, pad0Buf)) == 0) {
        dbgprintf("padOpenPort failed: %d\n", ret);
    }

    if (!initializePad(port, slot))
        dbgprintf("no pad on port 0 yet\n");

    if((ret = padPortOpen(1, 0, pad1Buf)) == 0) {
        dbgprintf("padOpenPort failed: %d\n", ret);
    }
    
    initializePad(1, 0);
}