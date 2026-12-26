#include "ungnu.h"
#include <stdlib.h>
#include <string.h>

static void oom(void)
{
	fputs("ungnu: out of memory\n", stderr);
	exit(2);
}

void *xmalloc(size_t n)
{
	void *p = malloc(n);

	if (!p)
		oom();
	return p;
}

void *xrealloc(void *p, size_t n)
{
	p = realloc(p, n);
	if (!p)
		oom();
	return p;
}

char *xstrdup(const char *s)
{
	size_t n = strlen(s) + 1;
	char *p = xmalloc(n);

	memcpy(p, s, n);
	return p;
}

int tok_copy(const char *src, const struct token *t, char *buf, size_t sz)
{
	size_t p = t->start, end = t->start + t->len, out = 0;

	while (p < end) {
		if (src[p] == '\\' && p + 1 < end) {
			if (src[p + 1] == '\n') {
				p += 2;
				continue;
			}
			if (src[p + 1] == '\r' && p + 2 < end && src[p + 2] == '\n') {
				p += 3;
				continue;
			}
		}
		if (out + 1 >= sz)
			return 0;
		buf[out++] = src[p++];
	}
	buf[out] = '\0';
	return 1;
}

int tok_eq_str(const char *src, const struct token *t, const char *s)
{
	size_t p = t->start, end = t->start + t->len, k = 0;

	while (p < end) {
		if (src[p] == '\\' && p + 1 < end) {
			if (src[p + 1] == '\n') {
				p += 2;
				continue;
			}
			if (src[p + 1] == '\r' && p + 2 < end && src[p + 2] == '\n') {
				p += 3;
				continue;
			}
		}
		if (s[k] == '\0' || src[p] != s[k])
			return 0;
		p++;
		k++;
	}
	return s[k] == '\0';
}

int strset_has(const struct strset *s, const char *name)
{
	int i;

	for (i = 0; i < s->n; i++) {
		if (strcmp(s->v[i], name) == 0)
			return 1;
	}
	return 0;
}

void strset_add(struct strset *s, const char *name)
{
	if (strset_has(s, name))
		return;
	s->v = xrealloc(s->v, (size_t)(s->n + 1) * sizeof(*s->v));
	s->v[s->n++] = xstrdup(name);
}

void strset_del(struct strset *s, const char *name)
{
	int i;

	for (i = 0; i < s->n; i++) {
		if (strcmp(s->v[i], name) == 0) {
			free(s->v[i]);
			s->v[i] = s->v[--s->n];
			return;
		}
	}
}

void strset_free(struct strset *s)
{
	int i;

	for (i = 0; i < s->n; i++)
		free(s->v[i]);
	free(s->v);
	s->v = NULL;
	s->n = 0;
}
