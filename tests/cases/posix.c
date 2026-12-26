#include <unistd.h>
#include <fcntl.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <time.h>
#include <poll.h>
#include <sys/mman.h>

int use_posix(int fd, const char *src, struct pollfd *pfd)
{
	char *copy = strdup(src);
	char *cut = strndup(src, 4);
	FILE *fp = popen("true", "r");
	struct sigaction sa;
	struct timespec ts;
	void *map;
	int n;

	n = fileno(fp);
	map = mmap(0, 4096, PROT_READ, MAP_PRIVATE, fd, 0);
	sigaction(SIGINT, 0, &sa);
	poll(pfd, 1, 0);
	clock_gettime(CLOCK_MONOTONIC, &ts);
	getline(&copy, &n, fp);
	pclose(fp);
	free(cut);
	free(copy);
	return n + (map != 0) + pfd->revents;
}
