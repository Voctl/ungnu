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

enum iface_kind {
	IF_FUNCTION,
	IF_BUILTIN,
	IF_EXTENSION,
	IF_KEYWORD,
	IF_VARIABLE,
	IF_SYNTAX,
	IF_HEADER,
	IF_HEADER_PREFIX
};

enum iface_origin {
	ORIGIN_GNU,
	ORIGIN_LINUX,
	ORIGIN_COMPILER,
	ORIGIN_POSIX,
	ORIGIN_BSD,
	ORIGIN_ISO
};

enum iface_safety {
	SAFETY_NONE,
	SAFETY_MANUAL,
	SAFETY_UNSAFE,
	SAFETY_AUTO
};

struct iface {
	char *name;
	enum iface_kind kind;
	enum iface_origin origin;
	char *standard;
	char *availability;
	char *suggestion;
	enum iface_safety safety;
	char *notes;
};

struct db {
	struct iface *items;
	int n;
};

int db_load(const char *path, struct db *db, char *err, size_t errsz);
void db_free(struct db *db);
const struct iface *db_lookup_symbol(const struct db *db, const char *name);
const struct iface *db_lookup_header(const struct db *db, const char *name);
int iface_is_issue(const struct iface *ifc);

int parse_args(int argc, char **argv, struct options *opt);
void usage(FILE *out);

#endif
