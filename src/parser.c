/* parser.c - directive parsing and local function definition checks.
 * See LICENSE file for copyright and license details.
 */
#include "ungnu.h"
#include <ctype.h>
#include <string.h>

/* whitespace and comments between # and the directive body */
static const char *skip_space(const char *p, const char *end)
{
	for (;;) {
		while (p < end && isspace((unsigned char)*p))
			p++;
		if (p + 1 < end && p[0] == '/' && p[1] == '*') {
			p += 2;
			while (p + 1 < end && !(p[0] == '*' && p[1] == '/'))
				p++;
			p = p + 1 < end ? p + 2 : end;
			continue;
		}
		if (p + 1 < end && p[0] == '/' && p[1] == '/') {
			p = end;
			continue;
		}
		break;
	}
	return p;
}

/* returns 0 if the identifier didn't fit in the output buffer */
static int read_ident(const char **pp, const char *end, char *out, size_t sz)
{
	const char *p = *pp;
	size_t raw = 0, n = 0;

	if (p >= end || !(isalpha((unsigned char)*p) || *p == '_'))
		return 0;
	while (p < end && (isalnum((unsigned char)*p) || *p == '_')) {
		if (n + 1 < sz)
			out[n++] = *p;
		raw++;
		p++;
	}
	out[n] = '\0';
	*pp = p;
	return raw < sz;
}

int parse_directive(const char *src, const struct token *tok,
		    struct directive *out)
{
	const char *p, *end;
	char kw[16];

	memset(out, 0, sizeof(*out));
	out->kind = DIR_OTHER;
	if (tok->type != TOK_DIRECTIVE || tok->len == 0)
		return 0;
	p = src + tok->start;
	end = p + tok->len;
	if (*p != '#')
		return 0;
	p = skip_space(p + 1, end);
	if (!read_ident(&p, end, kw, sizeof(kw)))
		return 0;

	if (strcmp(kw, "include") == 0) {
		char close;

		p = skip_space(p, end);
		if (p >= end || (*p != '<' && *p != '"'))
			return 0;
		close = *p == '<' ? '>' : '"';
		p++;
		{
			const char *q = p;
			size_t n;

			while (p < end && *p != close && *p != '\n')
				p++;
			if (p >= end || *p != close)
				return 0;
			n = (size_t)(p - q);
			if (n == 0 || n >= sizeof(out->name))
				return 0;
			memcpy(out->name, q, n);
			out->name[n] = '\0';
			out->kind = DIR_INCLUDE;
			out->system = close == '>';
		}
		return 0;
	}
	if (strcmp(kw, "define") == 0 || strcmp(kw, "undef") == 0) {
		p = skip_space(p, end);
		if (!read_ident(&p, end, out->name, sizeof(out->name)))
			return 0;
		out->kind = kw[0] == 'd' ? DIR_DEFINE : DIR_UNDEF;
		return 0;
	}
	if (strcmp(kw, "ifdef") == 0 || strcmp(kw, "ifndef") == 0) {
		p = skip_space(p, end);
		if (!read_ident(&p, end, out->name, sizeof(out->name)))
			return 0;
		out->kind = kw[2] == 'd' ? DIR_IFDEF : DIR_IFNDEF;
		return 0;
	}
	if (strcmp(kw, "if") == 0)
		out->kind = DIR_IF;
	else if (strcmp(kw, "elif") == 0)
		out->kind = DIR_ELIF;
	else if (strcmp(kw, "else") == 0)
		out->kind = DIR_ELSE;
	else if (strcmp(kw, "endif") == 0)
		out->kind = DIR_ENDIF;
	return 0;
}

int next_code(const struct token *toks, int ntok, int i)
{
	for (i++; i < ntok; i++) {
		if (toks[i].type != TOK_COMMENT && toks[i].type != TOK_DIRECTIVE)
			return i;
	}
	return ntok - 1;
}

int prev_code(const struct token *toks, int i)
{
	for (i--; i >= 0; i--) {
		if (toks[i].type != TOK_COMMENT && toks[i].type != TOK_DIRECTIVE)
			return i;
	}
	return -1;
}

int match_paren(const char *src, const struct token *toks, int ntok, int open)
{
	int depth = 0, i;

	for (i = open; i < ntok; i++) {
		if (toks[i].type != TOK_PUNCT)
			continue;
		if (tok_eq_str(src, &toks[i], "("))
			depth++;
		else if (tok_eq_str(src, &toks[i], ")")) {
			depth--;
			if (depth == 0)
				return i;
		}
	}
	return -1;
}

/* local functions hide the name everywhere in the file, not just inside
 * their body. top-level ident (...) { is all we look for; K&R and attributes
 * slip through, but that's fine for a heuristic. */
void find_local_defs(const char *src, const struct token *toks, int ntok,
		     struct strset *defs)
{
	int depth = 0, i;

	for (i = 0; i < ntok; i++) {
		enum tok_type type = toks[i].type;
		int n, close, after;
		char name[256];

		if (type == TOK_COMMENT || type == TOK_DIRECTIVE || type == TOK_EOF)
			continue;
		if (type == TOK_PUNCT && tok_eq_str(src, &toks[i], "{")) {
			depth++;
			continue;
		}
		if (type == TOK_PUNCT && tok_eq_str(src, &toks[i], "}")) {
			if (depth > 0)
				depth--;
			continue;
		}
		if (depth != 0 || type != TOK_IDENT)
			continue;
		n = next_code(toks, ntok, i);
		if (!tok_eq_str(src, &toks[n], "("))
			continue;
		close = match_paren(src, toks, ntok, n);
		if (close < 0)
			continue;
		after = next_code(toks, ntok, close);
		if (!tok_eq_str(src, &toks[after], "{"))
			continue;
		if (tok_copy(src, &toks[i], name, sizeof(name)))
			strset_add(defs, name);
	}
}
