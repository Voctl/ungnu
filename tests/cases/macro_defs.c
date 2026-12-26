#include <stdio.h>

#define asprintf my_asprintf
#define error(...) log_error(__VA_ARGS__)
#define UNUSED(x) ((void)(x))

static int my_asprintf(char **out, const char *fmt, ...)
{
	*out = 0;
	UNUSED(fmt);
	return 0;
}

static void log_error(const char *fmt, ...)
{
	UNUSED(fmt);
}

static int helper(void)
{
	char *s = 0;

	return asprintf(&s, "%s", "shadowed");
}

#undef asprintf

int main(void)
{
	char *s = 0;
	int n = asprintf(&s, "%d", 1);

	error(1, 0, "shadowed by a macro");
	printf("%d %d\n", n, helper());
	return 0;
}
