/* ungnu.h - shared types and declarations.
 * See LICENSE file for copyright and license details.
 */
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
int read_file(const char *path, char **data, size_t *len, char *err,
	      size_t errsz);

struct strset {
	char **v;
	int n;
};

int strset_has(const struct strset *s, const char *name);
void strset_add(struct strset *s, const char *name);
void strset_del(struct strset *s, const char *name);
void strset_free(struct strset *s);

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
int tok_copy(const char *src, const struct token *t, char *buf, size_t sz);
int tok_eq_str(const char *src, const struct token *t, const char *s);

enum dir_kind {
	DIR_OTHER,
	DIR_INCLUDE,
	DIR_DEFINE,
	DIR_UNDEF,
	DIR_IF,
	DIR_IFDEF,
	DIR_IFNDEF,
	DIR_ELIF,
	DIR_ELSE,
	DIR_ENDIF
};

struct directive {
	enum dir_kind kind;
	int system;
	char name[256];
};

int parse_directive(const char *src, const struct token *tok,
		    struct directive *out);
int next_code(const struct token *toks, int ntok, int i);
int prev_code(const struct token *toks, int i);
int match_paren(const char *src, const struct token *toks, int ntok, int open);
void find_local_defs(const char *src, const struct token *toks, int ntok,
		     struct strset *defs);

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

struct finding {
	int line;
	int col;
	char *name;
	const struct iface *ifc;
	int tok;
	int end_tok;
	int conditional;
	int transform_ok;
};

struct edit {
	size_t start;
	size_t end;
	char *text;
};

struct edits {
	struct edit *v;
	int n;
};

struct analysis {
	struct token *toks;
	int ntoks;
	struct finding *findings;
	int nfindings;
};

int analyze(const char *src, size_t len, const struct db *db,
	    struct analysis *out, char *err, size_t errsz);
void analysis_free(struct analysis *a);
int analysis_issue_count(const struct analysis *a);
void print_check(const char *path, const struct analysis *a);
void print_report(const char *path, const struct analysis *a);

void build_edits(const char *src, struct analysis *a, struct edits *out);
void edits_free(struct edits *e);
char *apply_edits(const char *src, size_t len, const struct edits *e,
		  size_t *outlen);
int write_file_atomic(const char *path, const char *data, size_t len,
		      char *err, size_t errsz);
void print_diff(const char *path, const char *old, size_t oldlen,
		const char *new, size_t newlen, const struct edits *e);

int parse_args(int argc, char **argv, struct options *opt);
void usage(FILE *out);

#endif
