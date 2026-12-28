#define _POSIX_C_SOURCE 200809L

#include "ungnu.h"
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int check(const char *source, size_t length, struct edit *items, int n,
		 const char *expected)
{
	struct edits edits = { items, n };
	char *result;
	size_t result_len;

	result = apply_edits(source, length, &edits, &result_len);
	if (!result || result_len != strlen(expected) ||
		strcmp(result, expected) != 0) {
		free(result);
		return 0;
	}
	free(result);
	return 1;
}

static int rejected(const char *source, size_t length, struct edit *items, int n)
{
	struct edits edits = { items, n };
	size_t result_len = 99;
	char *result = apply_edits(source, length, &edits, &result_len);

	if (result) {
		free(result);
		return 0;
	}
	return result_len == 0;
}

static int file_write_test(void)
{
	char path[] = "/tmp/ungnu-write-XXXXXX";
	char buf[32] = { 0 };
	char err[128];
	int fd;
	ssize_t n;

	fd = mkstemp(path);
	if (fd < 0)
		return 0;
	if (close(fd) < 0 || write_file_atomic(path, "replacement", 11, err,
						 sizeof(err)) < 0) {
		unlink(path);
		return 0;
	}
	fd = open(path, O_RDONLY);
	if (fd < 0) {
		unlink(path);
		return 0;
	}
	n = read(fd, buf, sizeof(buf) - 1);
	close(fd);
	unlink(path);
	return n == 11 && strcmp(buf, "replacement") == 0;
}

int main(void)
{
	struct edit one[] = {{ 1, 3, "X" }};
	struct edit longer[] = {{ 1, 2, "WXYZ" }};
	struct edit empty[] = {{ 1, 4, "" }};
	struct edit multiple[] = {{ 0, 1, "A" }, { 3, 5, "BCD" }};
	struct edit backwards[] = {{ 3, 2, "x" }};
	struct edit outside[] = {{ 0, 7, "x" }};
	struct edit overlap[] = {{ 0, 3, "x" }, { 2, 4, "y" }};
	struct edit unsorted[] = {{ 3, 4, "x" }, { 1, 2, "y" }};
	struct edits invalid = { NULL, 1 };
	size_t invalid_len = 1;

	if (!check("abcdef", 6, one, 1, "aXdef") ||
	    !check("abcdef", 6, longer, 1, "aWXYZcdef") ||
	    !check("abcdef", 6, empty, 1, "aef") ||
	    !check("abcdef", 6, multiple, 2, "AbcBCDf")) {
		fputs("edit replacement test failed\n", stderr);
		return 1;
	}
	if (!rejected("abcdef", 6, backwards, 1) ||
	    !rejected("abcdef", 6, outside, 1) ||
	    !rejected("abcdef", 6, overlap, 2) ||
	    !rejected("abcdef", 6, unsorted, 2)) {
		fputs("edit validation test failed\n", stderr);
		return 1;
	}
	if (apply_edits("x", 1, &invalid, &invalid_len) != NULL ||
	    invalid_len != 0) {
		fputs("null edit validation test failed\n", stderr);
		return 1;
	}
	if (!file_write_test()) {
		fputs("atomic file write test failed\n", stderr);
		return 1;
	}
	return 0;
}
