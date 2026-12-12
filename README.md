# echo_kmod — a FreeBSD character-device module

A minimal `/dev/echo` device: write bytes into it, read them back out.
Built on vega (ThinkPad T460s, FreeBSD) as a first driver-shaped kernel
module. Same structure as a real driver, with a 256-byte buffer standing
in for the hardware.

## Files

| File       | Purpose                                                        |
|------------|----------------------------------------------------------------|
| `echo.c`   | The module: `cdevsw` dispatch table, open/close/read/write handlers, load/unload handler |
| `Makefile` | Three lines — `KMOD`, `SRCS`, and `.include <bsd.kmod.mk>`, which pulls in the kernel-module build rules |

## Build

```sh
cd ~/dev/echo_mod
make
```

Produces `echo.ko`. Build errors in vim: `:make`, then `:copen` to jump to them.

## Load

```sh
sudo kldload ./echo.ko
ls -l /dev/echo          # should exist, mode 0666
dmesg | tail -1          # "VAGUE WIZARD: /dev/echo created"
kldstat | grep echo      # shows the kernel address and size of the loaded module
```

## Use

```sh
echo "hello from userland" > /dev/echo
cat /dev/echo
dmesg | tail -1          # "... got 20 bytes" (19 chars + newline)
```

## Unload

```sh
sudo kldunload echo
ls /dev/echo             # No such file or directory
dmesg | tail -1          # "VAGUE WIZARD: /dev/echo destroyed"
```

## How it works

- **`cdevsw`** is a struct of function pointers — the kernel calls `echo_write` when userland writes to `/dev/echo`, and so on. It is the C equivalent of implementing an interface.
- **`make_dev`** creates the `/dev/echo` node on load; **`destroy_dev`** removes it on unload. `d_version` and `d_name` are the only required fields in `cdevsw`.
- **`uiomove`** is the only way bytes cross between a user process and the kernel. The user's buffer lives in a different address space; you never touch it directly.
- **`DECLARE_MODULE(..., SI_SUB_DRIVERS, SI_ORDER_MIDDLE)`** registers the load/unload handler into the kernel's precedence-ordered init list — the same list `mi_startup` in `init_main.c` walks at boot.
- File-scope `static` means *private to this file*, not *constant*. The kernel is one namespace across thousands of files.

## Experiments and what they showed

### 1. Round trip (done)

Write 20 bytes, read them back, unload. Verified the full lifecycle.

### 2. Writing more than the buffer holds (done)

```sh
cat echo.c > /dev/echo
dmesg | tail -10
```

Result: a run of `got 255 bytes` lines, then `got 87 bytes`.

`echo_write` caps each write at `BUFSIZE - 1 = 255` and returns success,
so `cat` keeps calling write with the remainder. Each call overwrites the
buffer. Only the last 87 bytes of `echo.c` survive; `cat /dev/echo`
returns just the tail.

That is a *policy* — "last write wins, truncated to 255" — chosen without
noticing. A real device makes this choice deliberately: consume everything
in order (terminal), keep only the latest value (sensor), or block until
there is room (sound card). Worth deciding on purpose.

### 3. Unsigned wrap in `echo_read` (found while reading, fixed)

```c
amt = MIN(uio->uio_resid, echo_len - uio->uio_offset);
```

`size_t` is unsigned. If `uio_offset` ever exceeded `echo_len` (possible
via `lseek`), the subtraction would wrap to a huge value and the read
would run past the 256-byte buffer. Fix: guard the input before
subtracting, not the result after:

```c
if (uio->uio_offset >= echo_len)
	return (0);
```

Rule: with unsigned arithmetic, validate inputs, not results.

### 4. Spelling (fixed)

The kernel printed `VAUGE` because the source said `VAUGE`. Nothing in
the path interprets or corrects anything.

## Side finding

While testing, `dmesg` showed this as `wlan0` went down:

```
wlan0: ieee80211_node_get_txrate_dot11rate: called for VHT / unknown rate (type 0)!
```

A developer-placed "this shouldn't happen" warning in the Wi-Fi stack.
Not yet investigated; a thread with a function name on it.

## Next steps

- Decide the overflow policy in experiment 2 on purpose and implement it.
- Add a `sysctl` knob to the module.
- Read `/usr/src/sys/dev/iwm/` — find `attach` and the interrupt handler
  and notice they have the same shape as this file.
- Rebuild the kernel with `options VERBOSE_SYSINIT` and
  `debug.verbose_sysinit=1` to watch the sysinit list walk at boot.

