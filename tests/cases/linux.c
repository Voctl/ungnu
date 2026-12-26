#include <sys/epoll.h>
#include <sys/signalfd.h>
#include <sys/eventfd.h>
#include <sys/timerfd.h>
#include <sys/inotify.h>
#include <sys/prctl.h>
#include <linux/limits.h>

int use_linux(int sig)
{
	int ep = epoll_create1(0);
	int sfd = signalfd(-1, 0, 0);
	int efd = eventfd(0, 0);
	int tfd = timerfd_create(0, 0);
	int ifd = inotify_init1(0);

	epoll_ctl(ep, EPOLL_CTL_ADD, sfd, 0);
	epoll_wait(ep, 0, 0, 0);
	inotify_add_watch(ifd, "/tmp", 0);
	prctl(PR_SET_NAME, "x", 0, 0, 0);
	gettid();
	return ep + sfd + efd + tfd + ifd + sig;
}
