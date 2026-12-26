#include <stdio.h>

struct ops {
	int (*getline)(void);
	int asprintf;
};

static int error(int code)
{
	return code + 1;
}

int asprintf_helper(int x)
{
	return x;
}

static int local_typeof = 3;

int main(void)
{
	struct ops o = { 0, 0 };
	int my_asprintf = 2;
	const char *label = "asprintf";
	int x = error(my_asprintf);
	int y = o.asprintf;
	int z = local_typeof;

	/* error(1, 0, "x"); getline(&s, &n, f); */
	return x + y + z + (o.getline ? o.getline() : 0) +
	       (int)label[0] + asprintf_helper(1);
}
