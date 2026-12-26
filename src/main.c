#include "ungnu.h"
#include <stdlib.h>
#include <string.h>

static int run_file(const char *path, const struct db *db, enum mode mode,
		    int *had_issue)
{
	struct analysis a;
	char err[256], *src;
	size_t len;
	int rc = 0;

	if (read_file(path, &src, &len, err, sizeof(err)) < 0) {
		fprintf(stderr, "ungnu: %s: %s\n", path, err);
		return 2;
	}
	if (analyze(src, len, db, &a, err, sizeof(err)) < 0) {
		fprintf(stderr, "ungnu: %s: %s\n", path, err);
		free(src);
		return 2;
	}

	if (mode == MODE_CHECK) {
		print_check(path, &a);
		if (analysis_issue_count(&a) > 0)
			*had_issue = 1;
	} else if (mode == MODE_REPORT) {
		print_report(path, &a);
	} else {
		fprintf(stderr, "ungnu: %s: transformations are not implemented yet\n",
			path);
		rc = 2;
	}

	analysis_free(&a);
	free(src);
	return rc;
}

int main(int argc, char **argv)
{
	struct options opt;
	struct db db;
	char err[256];
	int i, status = 0, had_issue = 0;

	if (parse_args(argc, argv, &opt) < 0)
		return 2;

	if (opt.mode == MODE_HELP) {
		usage(stdout);
		free(opt.files);
		return 0;
	}
	if (opt.mode == MODE_VERSION) {
		printf("ungnu %s\n", UNGNU_VERSION);
		free(opt.files);
		return 0;
	}

	if (db_load(NULL, &db, err, sizeof(err)) < 0) {
		fprintf(stderr, "ungnu: %s\n", err);
		free(opt.files);
		return 2;
	}
	for (i = 0; i < opt.nfiles; i++) {
		int rc = run_file(opt.files[i], &db, opt.mode, &had_issue);

		if (rc > status)
			status = rc;
	}
	db_free(&db);
	free(opt.files);

	if (status == 0 && opt.mode == MODE_CHECK && had_issue)
		status = 1;
	return status;
}
