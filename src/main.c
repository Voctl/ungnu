/* main.c - entry point and per-file driver.
 * See LICENSE file for copyright and license details.
 */
#include "ungnu.h"
#include <stdlib.h>

static int run_file(const char *path, const struct db *db, enum mode mode,
		    int *had_issue)
{
	struct analysis a;
	struct edits ed;
	char err[256], *src, *dst = NULL;
	size_t len, dstlen = 0;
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
	build_edits(src, &a, &ed);

	if (mode == MODE_CHECK) {
		print_check(path, &a);
		if (analysis_issue_count(&a) > 0)
			*had_issue = 1;
	} else if (mode == MODE_REPORT) {
		print_report(path, &a);
	} else if (ed.n > 0) {
		dst = apply_edits(src, len, &ed, &dstlen);
		if (!dst) {
			fprintf(stderr, "ungnu: %s: invalid or overflowing edit set\n",
				path);
			rc = 2;
			goto done;
		}
		if (mode == MODE_DIFF) {
			print_diff(path, src, len, dst, dstlen, &ed);
		} else if (write_file_atomic(path, dst, dstlen, err,
					     sizeof(err)) < 0) {
			fprintf(stderr, "ungnu: %s: %s\n", path, err);
			rc = 2;
		}
		free(dst);
	}

	done:
	edits_free(&ed);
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

		/* 2 beats 1, 1 beats 0 */
		if (rc > status)
			status = rc;
	}
	db_free(&db);
	free(opt.files);

	if (status == 0 && opt.mode == MODE_CHECK && had_issue)
		status = 1;
	return status;
}
