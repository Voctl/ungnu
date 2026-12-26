#include <error.h>
#include <unistd.h>

int main(void)
{
	char *s = 0;

	if (getline(&s, 0, 0) < 0)
		return 1;
	return asprintf(&s, "%s", "x") < 0;
}
