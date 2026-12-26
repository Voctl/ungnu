#ifndef UNGNU_H
#define UNGNU_H

#include <stddef.h>
#include <stdio.h>

#define UNGNU_VERSION "0.1.0"

enum mode {
	MODE_NONE,
	MODE_CHECK,
	MODE_REPORT,
	MODE_FIX,
	MODE_DIFF,
	MODE_HELP,
	MODE_VERSION
};

struct options {
	enum mode mode;
	int nfiles;
	char **files;
};

int parse_args(int argc, char **argv, struct options *opt);
void usage(FILE *out);

#endif
