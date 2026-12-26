#include <stdio.h>

static int side_effect(int *p)
{
	return ++*p;
}

int classify(int x, int threshold)
{
	int a = __builtin_expect(x > 0, 1);
	int b = __builtin_expect((x == 0 ? 1 : 0), 0);
	int c = __builtin_expect(__builtin_expect(x, 1), 0);
	int d = __builtin_expect(side_effect(&x), 1L);
	int e = __builtin_expect(
		x * 2 + 1,
		0);
	long f = __builtin_expect(x, (1));
	int g = __builtin_expect(x,
		/* the hint below */
		1);
	int h = __builtin_expect(x, threshold);
	int k = sizeof __builtin_expect(x, 1);
	/* __builtin_expect(x, 1) stays in comments */
	const char *s = "__builtin_expect(x, 1)";

	(void)s;
	return a + b + c + d + e + (int)f + g + h + k;
}
