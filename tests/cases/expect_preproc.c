int pick(int x)
{
	int a = __builtin_expect(
#ifdef USE_X
		x
#else
		0
#endif
		, 1);

	return a;
}
