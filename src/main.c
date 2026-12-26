#include "ungnu.h"
#include <stdlib.h>

int main(int argc, char **argv)
{
	struct options opt;
	int i, status = 0;

	if (parse_args(argc, argv, &opt) < 0)
		return 2;

	switch (opt.mode) {
	case MODE_HELP:
		usage(stdout);
		break;
	case MODE_VERSION:
		printf("ungnu %s\n", UNGNU_VERSION);
		break;
	default:
		for (i = 0; i < opt.nfiles; i++) {
			fprintf(stderr, "ungnu: %s: analysis not implemented yet\n",
				opt.files[i]);
			status = 2;
		}
		break;
	}

	free(opt.files);
	return status;
}
