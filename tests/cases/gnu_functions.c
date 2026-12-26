#include <errno.h>
#include <error.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static char *fmt_alloc(const char *fmt, ...)
{
	va_list ap;
	char *s = NULL;

	va_start(ap, fmt);
	vasprintf(&s, fmt, ap);
	va_end(ap);
	return s;
}

char *grow(char *buf, char **line, size_t *cap, FILE *fp)
{
	if (getline(line, cap, fp) < 0)
		return buf;
	if (getdelim(line, cap, '\n', fp) < 0)
		return buf;
	error(1, errno, "cannot read %s", "input");
	error_at_line(2, 0, "file.c", 10, "not reached");
	asprintf(&buf, "%s", *line);
	buf = fmt_alloc("%s", *line);
	strdupa(*line);
	strndupa(*line, 4);
	canonicalize_file_name(*line);
	buf = get_current_dir_name();
	getopt_long(0, 0, "", 0, 0);
	return program_invocation_name;
}
