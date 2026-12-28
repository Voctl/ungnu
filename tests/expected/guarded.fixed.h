#ifndef GUARDED_H
#define GUARDED_H

#include <error.h>

static int check(int x)
{
	return __builtin_expect(x, 1);
}

#endif
