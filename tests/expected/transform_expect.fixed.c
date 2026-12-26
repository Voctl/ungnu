#include <stdio.h>

static int side_effect(int *p)
{
	return ++*p;
}

int classify(int x, int threshold)
{
	int a = ((long)(x > 0));
	int b = ((long)((x == 0 ? 1 : 0)));
	int c = ((long)(((long)(x))));
	int d = ((long)(side_effect(&x)));
	int e = ((long)(x * 2 + 1));
	long f = ((long)(x));
	int g = ((long)(x));
	int h = __builtin_expect(x, threshold);
	int k = sizeof ((long)(x));
	/* __builtin_expect(x, 1) stays in comments */
	const char *s = "__builtin_expect(x, 1)";

	(void)s;
	return a + b + c + d + e + (int)f + g + h + k;
}
