#include <sys/param.h>
#include <sys/module.h>
#include <sys/kernel.h>
#include <sys/systm.h>
#include <sys/conf.h>
#include <sys/uio.h>
#include <sys/malloc.h>

#define BUFSIZE 256

static d_open_t echo_open;
static d_close_t echo_close;
static d_read_t echo_read;
static d_write_t echo_write;

static struct cdevsw echo_cdevsw = {
	.d_version = D_VERSION,
	.d_open = echo_open,
	.d_close = echo_close,
	.d_read = echo_read,
	.d_write = echo_write,
	.d_name = "echo",
};

static struct cdev *echo_dev;
static char echo_buf[BUFSIZE];
static size_t echo_len;

static int
echo_open(struct cdev *dev, int oflags, int devtype, struct thread *td)
{
	return (0);
}

static int
echo_close(struct cdev *dev, int fflag, int devtype, struct thread *td)
{
	return (0);
}

static int
echo_write(struct cdev *dev, struct uio *uio, int ioflag)
{
	size_t amt;
	int error;

	amt = MIN(uio->uio_resid, BUFSIZE - 1);
	error = uiomove(echo_buf, amt, uio);
	if (error != 0)
		return (error);
	echo_buf[amt] = '\0';
	echo_len = amt;
	printf("VAGUE WIZARD: /dev/echo got %zu bytes\n", amt);
	return (0);
}

static int
echo_read(struct cdev *dev, struct uio *uio, int ioflag)
{
	size_t amt;

	if (uio->uio_offset >= echo_len)
		return (0);
	amt = MIN(uio->uio_resid, echo_len - uio->uio_offset);
	if (amt == 0)
		return (0);
	return (uiomove(echo_buf + uio->uio_offset, amt, uio));
}

static int
echo_handler(module_t mod, int event, void *arg)
{
	switch (event) {
	case MOD_LOAD:
		echo_dev = make_dev(&echo_cdevsw, 0, UID_ROOT, GID_WHEEL,
				0666, "echo");
		printf("VAGUE WIZARD: /dev/echo created\n");
		return (0);
	case MOD_UNLOAD:
		destroy_dev(echo_dev);
		printf("VAGUE WIZARD: /dev/echo destroyed\n");
		return (0);
	default:
		return (EOPNOTSUPP);
	}
}

static moduledata_t echo_mod = { "echo", echo_handler, NULL };
DECLARE_MODULE(echo, echo_mod, SI_SUB_DRIVERS, SI_ORDER_MIDDLE);

