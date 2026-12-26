#include <stdio.h>
#include <string.h>

static int compare(const char *a, const char *b)
{
	return strcmp(a, b);
}

int main(int argc, char **argv)
{
	if (argc > 1 && compare(argv[0], argv[1]) == 0)
		printf("same program name, twice\n");
	return 0;
}
