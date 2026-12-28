#include <sys/epoll.h>

#ifdef __linux__
static int linux_events(void)
{
	int fd = epoll_create1(0);
	int fast = __builtin_expect(fd >= 0, 1);

	return fast;
}
#endif

#if 0
int dead(void)
{
	return asprintf(0, "x");
}
#endif

static int portable(int x)
{
	return __builtin_expect(x > 0, 1) ? x : -x;
}

#ifndef CONFIG_FAST
#define CONFIG_FAST 0
#endif

#if CONFIG_FAST
static int fast(int x)
{
	return __builtin_expect(x, 0);
}
#endif
