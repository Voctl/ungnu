/* lexer.c - C tokenizer.
 * See LICENSE file for copyright and license details.
 */
#include "ungnu.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *const keywords[] = {
	"auto", "break", "case", "char", "const", "continue", "default", "do",
	"double", "else", "enum", "extern", "float", "for", "goto", "if",
	"inline", "int", "long", "register", "restrict", "return", "short",
	"signed", "sizeof", "static", "struct", "switch", "typedef", "union",
	"unsigned", "void", "volatile", "while", "_Alignas", "_Alignof",
	"_Atomic", "_Bool", "_Complex", "_Generic", "_Imaginary", "_Noreturn",
	"_Static_assert", "_Thread_local"
};

struct lexer {
	const char *src;
	size_t len;
	size_t pos;
	size_t line_start;
	int line;
	int at_bol;
};

static int is_ident_start(unsigned char c)
{
	/* high bytes pass through as-is, so utf-8 identifiers don't break lexing */
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' ||
	       c >= 0x80;
}

static int is_ident_char(unsigned char c)
{
	return is_ident_start(c) || (c >= '0' && c <= '9');
}

static int is_digit(unsigned char c)
{
	return c >= '0' && c <= '9';
}

/* Backslash-newline, the only line splice C has. */
static size_t splice_len(const char *s, size_t len, size_t i)
{
	if (i >= len || s[i] != '\\')
		return 0;
	if (i + 1 < len && s[i + 1] == '\n')
		return 2;
	if (i + 2 < len && s[i + 1] == '\r' && s[i + 2] == '\n')
		return 3;
	return 0;
}

static void newline(struct lexer *lx, size_t next)
{
	lx->line++;
	lx->line_start = next;
	lx->at_bol = 1;
}

static void emit(struct token **toks, int *ntok, int *cap, enum tok_type type,
		 size_t start, size_t end, int line, int col)
{
	if (*ntok == *cap) {
		*cap = *cap ? *cap * 2 : 128;
		*toks = xrealloc(*toks, (size_t)*cap * sizeof(**toks));
	}
	(*toks)[*ntok].type = type;
	(*toks)[*ntok].line = line;
	(*toks)[*ntok].col = col;
	(*toks)[*ntok].start = start;
	(*toks)[*ntok].len = end - start;
	(*ntok)++;
}

static int span_eq(const char *src, size_t start, size_t len, const char *lit)
{
	size_t p = start, end = start + len, k = 0;

	while (p < end) {
		size_t n = splice_len(src, end, p);

		if (n) {
			p += n;
			continue;
		}
		if (lit[k] == '\0' || src[p] != lit[k])
			return 0;
		p++;
		k++;
	}
	return lit[k] == '\0';
}

static int is_keyword(const char *src, size_t start, size_t len)
{
	size_t i;

	for (i = 0; i < sizeof(keywords) / sizeof(keywords[0]); i++) {
		if (span_eq(src, start, len, keywords[i]))
			return 1;
	}
	return 0;
}

/* Returns 0 if the literal ran into a newline or EOF. */
static int scan_quoted(struct lexer *lx, char quote, size_t start_line)
{
	lx->pos++;
	while (lx->pos < lx->len) {
		size_t n = splice_len(lx->src, lx->len, lx->pos);
		char c = lx->src[lx->pos];

		if (n) {
			lx->pos += n;
			newline(lx, lx->pos);
			continue;
		}
		if (c == '\\') {
			lx->pos++;
			if (lx->pos < lx->len) {
				if (lx->src[lx->pos] == '\n')
					newline(lx, lx->pos + 1);
				lx->pos++;
			}
			continue;
		}
		if (c == quote) {
			lx->pos++;
			return 1;
		}
		if (c == '\n')
			break;
		lx->pos++;
	}
	(void)start_line;
	return 0;
}

/* numbers are scanned loosely; we never evaluate them */
static void lex_number(struct lexer *lx)
{
	char prev = 0;

	while (lx->pos < lx->len) {
		unsigned char c = (unsigned char)lx->src[lx->pos];

		if (is_ident_char(c) || c == '.') {
			prev = (char)c;
			lx->pos++;
		} else if ((c == '+' || c == '-') &&
			   (prev == 'e' || prev == 'E' || prev == 'p' || prev == 'P')) {
			prev = (char)c;
			lx->pos++;
		} else {
			break;
		}
	}
}

static int block_comment(struct lexer *lx)
{
	lx->pos += 2;
	while (lx->pos < lx->len) {
		if (lx->src[lx->pos] == '*' && lx->pos + 1 < lx->len &&
		    lx->src[lx->pos + 1] == '/') {
			lx->pos += 2;
			return 1;
		}
		if (lx->src[lx->pos] == '\n')
			newline(lx, lx->pos + 1);
		lx->pos++;
	}
	return 0;
}

static void line_comment(struct lexer *lx)
{
	lx->pos += 2;
	while (lx->pos < lx->len) {
		size_t n = splice_len(lx->src, lx->len, lx->pos);

		if (n) {
			lx->pos += n;
			newline(lx, lx->pos);
		} else if (lx->src[lx->pos] == '\n') {
			break;
		} else {
			lx->pos++;
		}
	}
}

/* A directive runs to the end of its logical line. Newlines inside block
 * comments do not end it; backslash-newline never does. */
static void lex_directive(struct lexer *lx)
{
	enum { NORMAL, BLOCK, LINE, QUOTED } state = NORMAL;
	char quote = 0;

	lx->pos++;
	while (lx->pos < lx->len) {
		size_t n = splice_len(lx->src, lx->len, lx->pos);
		char c = lx->src[lx->pos];

		if (n) {
			lx->pos += n;
			newline(lx, lx->pos);
			continue;
		}
		if (state == BLOCK) {
			if (c == '*' && lx->pos + 1 < lx->len &&
			    lx->src[lx->pos + 1] == '/') {
				lx->pos += 2;
				state = NORMAL;
			} else {
				if (c == '\n')
					newline(lx, lx->pos + 1);
				lx->pos++;
			}
			continue;
		}
		if (state == LINE) {
			if (c == '\n')
				break;
			lx->pos++;
			continue;
		}
		if (state == QUOTED) {
			if (c == '\\' && lx->pos + 1 < lx->len) {
				lx->pos += 2;
			} else {
				if (c == quote)
					state = NORMAL;
				else if (c == '\n')
					break;
				lx->pos++;
			}
			continue;
		}
		if (c == '\n')
			break;
		if (c == '/' && lx->pos + 1 < lx->len && lx->src[lx->pos + 1] == '*') {
			lx->pos += 2;
			state = BLOCK;
		} else if (c == '/' && lx->pos + 1 < lx->len &&
			   lx->src[lx->pos + 1] == '/') {
			lx->pos += 2;
			state = LINE;
		} else if (c == '"' || c == '\'') {
			lx->pos++;
			state = QUOTED;
			quote = c;
		} else {
			lx->pos++;
		}
	}
}

/* longer operators first, otherwise << would split <<= into two tokens */
static size_t match_op(const char *s, size_t len, size_t pos)
{
	static const char *const ops[] = {
		"...", "<<=", ">>=", "->", "++", "--", "<<", ">>", "<=", ">=",
		"==", "!=", "&&", "||", "+=", "-=", "*=", "/=", "%=", "&=", "|=",
		"^=", "##"
	};
	size_t i;

	for (i = 0; i < sizeof(ops) / sizeof(ops[0]); i++) {
		size_t n = strlen(ops[i]);

		if (pos + n <= len && memcmp(s + pos, ops[i], n) == 0)
			return n;
	}
	return 0;
}

int lex(const char *src, size_t len, struct token **out, int *nout,
	char *err, size_t errsz)
{
	struct lexer lx = { src, len, 0, 0, 1, 1 };
	struct token *toks = NULL;
	int ntok = 0, cap = 0;

	while (lx.pos < lx.len) {
		size_t start = lx.pos, n;
		int line = lx.line, col = (int)(start - lx.line_start) + 1;
		unsigned char c = (unsigned char)src[lx.pos];
		int bol;

		n = splice_len(src, len, lx.pos);
		if (n) {
			lx.pos += n;
			newline(&lx, lx.pos);
			continue;
		}
		if (c == '\n') {
			lx.pos++;
			newline(&lx, lx.pos);
			continue;
		}
		if (c == ' ' || c == '\t' || c == '\r' || c == '\f' || c == '\v') {
			lx.pos++;
			continue;
		}
		if (c == '/' && lx.pos + 1 < lx.len && src[lx.pos + 1] == '*') {
			if (!block_comment(&lx)) {
				snprintf(err, errsz, "line %d: unterminated comment", line);
				goto fail;
			}
			emit(&toks, &ntok, &cap, TOK_COMMENT, start, lx.pos, line, col);
			continue;
		}
		if (c == '/' && lx.pos + 1 < lx.len && src[lx.pos + 1] == '/') {
			line_comment(&lx);
			emit(&toks, &ntok, &cap, TOK_COMMENT, start, lx.pos, line, col);
			continue;
		}

		bol = lx.at_bol;
		lx.at_bol = 0;

		if (c == '#' && bol) {
			lex_directive(&lx);
			emit(&toks, &ntok, &cap, TOK_DIRECTIVE, start, lx.pos, line, col);
			continue;
		}

		if (is_ident_start(c)) {
			size_t p = lx.pos;
			size_t firstlen;

			while (p < len) {
				n = splice_len(src, len, p);
				if (n) {
					lx.line++;
					p += n;
					lx.line_start = p;
					continue;
				}
				if (!is_ident_char((unsigned char)src[p]))
					break;
				p++;
			}
			lx.pos = p;
			firstlen = p - start;
			if (lx.pos < lx.len &&
			    (src[lx.pos] == '"' || src[lx.pos] == '\'') &&
			    ((firstlen == 1 && (src[start] == 'L' || src[start] == 'u' ||
						src[start] == 'U')) ||
			     (firstlen == 2 && src[start] == 'u' && src[start + 1] == '8'))) {
				char q = src[lx.pos];

				lx.at_bol = 0;
				if (!scan_quoted(&lx, q, line)) {
					snprintf(err, errsz,
						 "line %d: unterminated %s literal", line,
						 q == '"' ? "string" : "character");
					goto fail;
				}
				lx.at_bol = 0;
				emit(&toks, &ntok, &cap,
				     q == '"' ? TOK_STRING : TOK_CHAR,
				     start, lx.pos, line, col);
				continue;
			}
			emit(&toks, &ntok, &cap,
			     is_keyword(src, start, firstlen) ? TOK_KEYWORD : TOK_IDENT,
			     start, lx.pos, line, col);
			continue;
		}
		if (is_digit(c) ||
		    (c == '.' && lx.pos + 1 < lx.len &&
		     is_digit((unsigned char)src[lx.pos + 1]))) {
			lex_number(&lx);
			emit(&toks, &ntok, &cap, TOK_NUMBER, start, lx.pos, line, col);
			continue;
		}
		if (c == '"' || c == '\'') {
			if (!scan_quoted(&lx, (char)c, line)) {
				snprintf(err, errsz, "line %d: unterminated %s literal",
					 line, c == '"' ? "string" : "character");
				goto fail;
			}
			lx.at_bol = 0;
			emit(&toks, &ntok, &cap, c == '"' ? TOK_STRING : TOK_CHAR,
			     start, lx.pos, line, col);
			continue;
		}

		n = match_op(src, len, lx.pos);
		if (n) {
			lx.pos += n;
			emit(&toks, &ntok, &cap, TOK_OP, start, lx.pos, line, col);
			continue;
		}
		if (strchr("+-*/%=<>!&|^~", c)) {
			lx.pos++;
			emit(&toks, &ntok, &cap, TOK_OP, start, lx.pos, line, col);
			continue;
		}
		if (strchr("[](){},;:.?#", c)) {
			lx.pos++;
			emit(&toks, &ntok, &cap, TOK_PUNCT, start, lx.pos, line, col);
			continue;
		}
		snprintf(err, errsz, "line %d: invalid character 0x%02x", line,
			 (unsigned)c);
		goto fail;
	}

	emit(&toks, &ntok, &cap, TOK_EOF, len, len, lx.line,
	     (int)(len - lx.line_start) + 1);
	*out = toks;
	*nout = ntok;
	return 0;

fail:
	free(toks);
	return -1;
}
