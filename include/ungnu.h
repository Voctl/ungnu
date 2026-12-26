#ifndef UNGNU_H
#define UNGNU_H

#include <stddef.h>
#include <stdio.h>

#define UNGNU_VERSION "0.1.0"

enum mode {
	MODE_NONE,
	MODE_CHECK,
	MODE_REPORT,
	MODE_FIX,
	MODE_DIFF,
	MODE_HELP,
	MODE_VERSION
};

struct options {
	enum mode mode;
	int nfiles;
	char **files;
};

void *xmalloc(size_t n);
void *xrealloc(void *p, size_t n);
char *xstrdup(const char *s);

enum tok_type {
	TOK_EOF,
	TOK_IDENT,
	TOK_KEYWORD,
	TOK_NUMBER,
	TOK_STRING,
	TOK_CHAR,
	TOK_OP,
	TOK_PUNCT,
	TOK_COMMENT,
	TOK_DIRECTIVE
};

struct token {
	enum tok_type type;
	int line;
	int col;
	size_t start;
	size_t len;
};

int lex(const char *src, size_t len, struct token **out, int *nout,
	char *err, size_t errsz);

int parse_args(int argc, char **argv, struct options *opt);
void usage(FILE *out);

#endif
