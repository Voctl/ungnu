#include <err.h>
#include <sys/queue.h>
#include <sys/event.h>
#include <stdio.h>
#include <string.h>

int use_bsd(int fd, const char *s, struct kevent *ev)
{
	char buf[16];
	int kq = kqueue();
	int n = kevent(kq, 0, 0, ev, 1, 0);
	int m = fgetln((FILE *)0, (size_t *)0) != 0;
	int r = pledge("stdio", 0);
	int u = unveil("/tmp", "r");

	strlcpy(buf, s, sizeof(buf));
	strlcat(buf, s, sizeof(buf));
	n += (int)arc4random();
	n += (int)arc4random_uniform(4);
	strmode(0, buf);
	setprogname("demo");
	n += getprogname() != 0;
	warn("warning");
	warnx("warning %s", s);
	err(1, "failure");
	errx(1, "failure %s", s);
	return n + m + r + u + fd + (int)strlen(buf);
}

struct item {
	int value;
	TAILQ_ENTRY(item) entries;
};

int use_extensions(int x)
{
	int y = ({ int t = x + 1; t * 2; });
	typeof(x) z = __builtin_expect(x, 1);
	__attribute__((unused)) int a = 0;
	int b = __builtin_constant_p(x);
	int c = __builtin_expect_with_probability(x, 1, 0.9);
	int d = __builtin_types_compatible_p(typeof(x), int);
	unsigned e = __builtin_bswap32((unsigned)x);
	int f = __builtin_offsetof(struct item, value);
	int g = __builtin_unreachable != 0;

	__asm__("nop");
	asm("nop");
	__extension__ z += 1;
	__auto_type q = &z;
	int * __restrict p = q;

	(void)a;
	(void)d;
	(void)g;
	return y + z + a + b + c + (int)e + f + (int)__alignof__(int) + (p != 0);
}
