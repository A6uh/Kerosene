// The source of kNatCode in src/pads.cpp (the native pads). It is compiled by itself, position independent, and its bytes
// are kept in pads.cpp; tests\pads\pads_test.cpp runs those bytes.
//   clang-cl /nologo /c /O1 /GS- /Gy /Oi- native_stub.c     then the bytes of the function (no relocations allowed)
// It stands in the pad objects' table in the place of their update, runs on the game's input thread and must outlive
// Kerosene.asi (a thread can still be in it when that's unloaded), so it calls nothing but what its data block points at.
// 0x1122334455667788 is where that block's address goes.
typedef unsigned char u8;
typedef unsigned int u32;
typedef unsigned long long u64;

typedef struct {
    // As StubData, which the rest of pads.cpp writes.
    void (*orig)(u8* pad);  // the update that was in the table
    volatile u64 until;
    u64 (*now)(void);
    volatile u32 keep;
    u32 magic;
    volatile u64 injUntil;
    volatile float injLT, injRT;
    volatile u64 zeroUntil, zeroRUntil;
    volatile u32 gkeep, orBits;
    volatile u64 orUntil, gUntil;
    // The native pads' own.
    volatile u64 seenAt;    // +88  when a pad object with a pad was last updated
    u8* volatile active;    // +96  the pad object any button was last down on
    volatile u32 seen;      // +104 its buttons, before the filter (GameInput's bits)
    u32 bits[16];           // +108 the game's button numbers as GameInput's bits
    u8* volatile owner[16]; // +176 each button's: the pad object it was last down on. A press handed on later is its alone
} Nat;

// The pad object, as the update leaves it.
#define THERE(p) (*(volatile u8*)((p) + 0x45C))
#define BUTTONS(p) (*(volatile u32*)((p) + 0x30))         // a bit for each button number
#define PRESSED(p) (*(volatile u32*)((p) + 0x4A8))        // what the buttons are made from
#define VALUE(p, n) (((volatile u32*)((p) + 0x48))[n])    // floats: 0 and 1 the triggers, then a button's number
#define STICK(p, n) (((volatile u32*)((p) + 0x38))[n])    // floats: left x y, right x y

// The GameInput stub's rules, in its order. A button Kerosene doesn't know, or one that isn't changed: as the layer has it.
void natUpdate(u8* pad) {
    Nat* volatile at = (Nat*)0x1122334455667788ull;  // volatile: one copy of the address in the code
    Nat* d = at;
    u64 now;
    u32 was, is, raw = 0, keep = ~0u, add = 0, n;
    d->orig(pad);
    if (THERE(pad) != 1) return;
    now = d->now();
    was = is = BUTTONS(pad);
    for (n = 2; n < 16; ++n)
        if (was >> n & 1) raw |= d->bits[n], d->owner[n] = pad;
    if (raw || !d->active) d->active = pad;
    if (d->active == pad) d->seen = raw, d->seenAt = now;
    if (now < d->until) keep = d->keep;
    if (now < d->gUntil) {
        keep &= d->gkeep;
        if (now < d->orUntil) add = d->orBits;
    }
    for (n = 2; n < 16; ++n) {
        const u32 bit = d->bits[n], one = 1u << n;
        const u32 down = ((add & bit) && d->owner[n] == pad) || ((was & one) && (keep & bit));
        if (!bit || down == (was >> n & 1)) continue;
        is ^= one;
        VALUE(pad, n) = down ? 0x3F800000u : 0;
    }
    if (is != was) PRESSED(pad) = BUTTONS(pad) = is;
    if (now < d->zeroUntil) VALUE(pad, 0) = VALUE(pad, 1) = STICK(pad, 0) = STICK(pad, 1) = 0;
    if (now < d->zeroRUntil) STICK(pad, 2) = STICK(pad, 3) = 0;
}
