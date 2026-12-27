/* args.c - command-line parsing.
 * See LICENSE file for copyright and license details.
 */
#include "ungnu.h"
#include <stdlib.h>
#include <string.h>

void usage(FILE *out)
{
	fputs("usage: ungnu --check file...\n"
	      "       ungnu --report file...\n"
	      "       ungnu --fix file...\n"
	      "       ungnu --diff file...\n"
	      "       ungnu --help\n"
	      "       ungnu --version\n", out);
}

static int set_mode(struct options *opt, enum mode mode, const char *flag)
{
	if (opt->mode != MODE_NONE) {
		fprintf(stderr, "ungnu: %s: only one action may be given\n", flag);
		return -1;
	}
	opt->mode = mode;
	return 0;
}

int parse_args(int argc, char **argv, struct options *opt)
{
	int i, files_done = 0;

	memset(opt, 0, sizeof(*opt));
	opt->files = malloc((size_t)argc * sizeof(*opt->files));
	if (!opt->files) {
		fputs("ungnu: out of memory\n", stderr);
		return -1;
	}

	/* files and options can be mixed, except after -- */
	for (i = 1; i < argc; i++) {
		char *arg = argv[i];

		if (files_done || arg[0] != '-' || arg[1] == '\0') {
			opt->files[opt->nfiles++] = arg;
			continue;
		}
		if (strcmp(arg, "--") == 0) {
			files_done = 1;
		} else if (strcmp(arg, "--check") == 0) {
			if (set_mode(opt, MODE_CHECK, arg) < 0)
				goto fail;
		} else if (strcmp(arg, "--report") == 0) {
			if (set_mode(opt, MODE_REPORT, arg) < 0)
				goto fail;
		} else if (strcmp(arg, "--fix") == 0) {
			if (set_mode(opt, MODE_FIX, arg) < 0)
				goto fail;
		} else if (strcmp(arg, "--diff") == 0) {
			if (set_mode(opt, MODE_DIFF, arg) < 0)
				goto fail;
		} else if (strcmp(arg, "--help") == 0) {
			if (set_mode(opt, MODE_HELP, arg) < 0)
				goto fail;
		} else if (strcmp(arg, "--version") == 0) {
			if (set_mode(opt, MODE_VERSION, arg) < 0)
				goto fail;
		} else {
			fprintf(stderr, "ungnu: unknown option: %s\n", arg);
			usage(stderr);
			goto fail;
		}
	}

	if (opt->mode == MODE_NONE) {
		fputs("ungnu: no action specified\n", stderr);
		usage(stderr);
		goto fail;
	}
	if (opt->mode != MODE_HELP && opt->mode != MODE_VERSION && opt->nfiles == 0) {
		fputs("ungnu: no input files\n", stderr);
		usage(stderr);
		goto fail;
	}
	return 0;

fail:
	free(opt->files);
	opt->files = NULL;
	return -1;
}
