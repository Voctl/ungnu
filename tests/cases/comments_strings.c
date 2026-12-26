/*
 * asprintf(3) and getline() are mentioned here.
 * #include <error.h>
 */
// epoll_create1(0); error.h
const char *doc = "asprintf(s, \"%d\", 1) getline error.h __builtin_expect(x, 1)";
const char *quoted = "escaped \" asprintf( and \\";
char c1 = 'a';
char c2 = '\'';
char c3 = '"';
char c4 = '\\';

int main(void)
{
	const char *ml = "multi";

	/* asprintf(&ml, "%s", ml); */
	// error_at_line(1, 0, "f", 1, "x");
	return doc[0] + quoted[0] + c1 + c2 + c3 + c4 + ml[0];
}
