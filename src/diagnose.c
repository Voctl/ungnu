/* diagnose.c - --check and --report output.
 * See LICENSE file for copyright and license details.
 */
#include "ungnu.h"
#include <string.h>

static const char *label(const struct iface *ifc)
{
	switch (ifc->kind) {
	case IF_HEADER:
	case IF_HEADER_PREFIX:
		switch (ifc->origin) {
		case ORIGIN_GNU: return "GNU header";
		case ORIGIN_LINUX: return "Linux header";
		case ORIGIN_COMPILER: return "compiler header";
		case ORIGIN_POSIX: return "POSIX header";
		case ORIGIN_BSD: return "BSD header";
		case ORIGIN_ISO: return "ISO C header";
		}
		break;
	case IF_BUILTIN:
		return "compiler builtin";
	case IF_EXTENSION:
	case IF_KEYWORD:
	case IF_SYNTAX:
		if (ifc->origin == ORIGIN_GNU)
			return "GNU extension";
		if (ifc->origin == ORIGIN_COMPILER)
			return "compiler extension";
		return "extension";
	case IF_VARIABLE:
		switch (ifc->origin) {
		case ORIGIN_GNU: return "GNU variable";
		case ORIGIN_LINUX: return "Linux variable";
		case ORIGIN_COMPILER: return "compiler variable";
		case ORIGIN_POSIX: return "POSIX variable";
		case ORIGIN_BSD: return "BSD variable";
		case ORIGIN_ISO: return "ISO C variable";
		}
		break;
	case IF_FUNCTION:
		switch (ifc->origin) {
		case ORIGIN_GNU: return "GNU interface";
		case ORIGIN_LINUX: return "Linux interface";
		case ORIGIN_COMPILER: return "compiler interface";
		case ORIGIN_POSIX: return "POSIX interface";
		case ORIGIN_BSD: return "BSD interface";
		case ORIGIN_ISO: return "ISO C interface";
		}
		break;
	}
	return "interface";
}

static const char *origin_name(enum iface_origin origin)
{
	switch (origin) {
	case ORIGIN_GNU: return "GNU";
	case ORIGIN_LINUX: return "Linux";
	case ORIGIN_COMPILER: return "compiler";
	case ORIGIN_POSIX: return "POSIX";
	case ORIGIN_BSD: return "BSD";
	case ORIGIN_ISO: return "ISO";
	}
	return "?";
}

int analysis_issue_count(const struct analysis *a)
{
	int i, n = 0;

	for (i = 0; i < a->nfindings; i++) {
		if (iface_is_issue(a->findings[i].ifc))
			n++;
	}
	return n;
}

void print_check(const char *path, const struct analysis *a)
{
	int i;

	for (i = 0; i < a->nfindings; i++) {
		const struct finding *f = &a->findings[i];
		const struct iface *ifc = f->ifc;
		const char *suggestion = *ifc->suggestion ? ifc->suggestion : "none";

		if (i > 0)
			putchar('\n');
		printf("%s:%d: %s: %s\n", path, f->line, label(ifc), f->name);
		printf("  portability: %s\n", ifc->standard);
		printf("  suggestion: %s\n", suggestion);
		if (ifc->safety != SAFETY_AUTO)
			puts("  automatic replacement: unavailable");
		else if (f->conditional)
			puts("  automatic replacement: unavailable (conditional compilation)");
		else if (f->transform_ok)
			puts("  automatic replacement: available (--fix)");
		else
			puts("  automatic replacement: unavailable (pattern not matched)");
		if (f->conditional)
			puts("  context: conditional compilation");
	}
}

void print_report(const char *path, const struct analysis *a)
{
	int i, count[6] = { 0, 0, 0, 0, 0, 0 };
	int issues = analysis_issue_count(a);

	for (i = 0; i < a->nfindings; i++)
		count[a->findings[i].ifc->origin]++;

	printf("%s: %d finding%s, %d portability issue%s\n", path,
	       a->nfindings, a->nfindings == 1 ? "" : "s",
	       issues, issues == 1 ? "" : "s");
	printf("  by origin:");
	for (i = 0; i < 6; i++)
		printf(" %s %d", origin_name((enum iface_origin)i), count[i]);
	putchar('\n');

	for (i = 0; i < a->nfindings; i++) {
		const struct finding *f = &a->findings[i];
		const struct iface *ifc = f->ifc;
		const char *suggestion = *ifc->suggestion ? ifc->suggestion : "none";

		putchar('\n');
		printf("%s:%d: %s [%s%s]\n", path, f->line, f->name, label(ifc),
		       f->conditional ? ", conditional compilation" : "");
		printf("  standard: %s\n", ifc->standard);
		printf("  availability: %s\n", ifc->availability);
		printf("  suggestion: %s\n", suggestion);
		printf("  safety: %s\n",
		       ifc->safety == SAFETY_AUTO ? "automatic" :
		       ifc->safety == SAFETY_MANUAL ? "manual" :
		       ifc->safety == SAFETY_UNSAFE ? "unsafe" : "none");
		if (*ifc->notes)
			printf("  notes: %s\n", ifc->notes);
	}
}
