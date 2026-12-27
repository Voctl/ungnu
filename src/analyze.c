/* analyze.c - token scan and interface lookup.
 * See LICENSE file for copyright and license details.
 */
#include "ungnu.h"
#include <stdlib.h>
#include <string.h>

static void add_finding(struct analysis *a, int *cap, const struct iface *ifc,
			const char *name, const struct token *tok, int tokidx,
			int endtok)
{
	struct finding *f;

	if (a->nfindings == *cap) {
		*cap = *cap ? *cap * 2 : 16;
		a->findings = xrealloc(a->findings,
				       (size_t)*cap * sizeof(*a->findings));
	}
	f = &a->findings[a->nfindings++];
	f->line = tok->line;
	f->col = tok->col;
	f->name = xstrdup(name);
	f->ifc = ifc;
	f->tok = tokidx;
	f->end_tok = endtok;
	f->conditional = 0;
	f->transform_ok = 0;
}

static int is_call(const char *src, const struct token *toks, int ntok, int i,
		   int *open_out)
{
	int n = next_code(toks, ntok, i);

	if (!tok_eq_str(src, &toks[n], "("))
		return 0;
	if (open_out)
		*open_out = n;
	return 1;
}

int analyze(const char *src, size_t len, const struct db *db,
	    struct analysis *out, char *err, size_t errsz)
{
	struct analysis a;
	struct strset local = { NULL, 0 }, shadow = { NULL, 0 };
	unsigned char *depth;
	const struct iface *stmt;
	int cap = 0, i, guard_open = -1, guard_close = -1, level = 0;
	char name[256];

	memset(out, 0, sizeof(*out));
	memset(&a, 0, sizeof(a));
	if (lex(src, len, &a.toks, &a.ntoks, err, errsz) < 0)
		return -1;

	find_local_defs(src, a.toks, a.ntoks, &local);

	/* whole-file include guard: first non-comment token is #ifndef NAME
	 * and its matching #endif ends up as the last real token. */
	depth = xmalloc((size_t)a.ntoks);
	for (i = 0; i < a.ntoks && a.toks[i].type == TOK_COMMENT; i++)
		;
	if (i < a.ntoks && a.toks[i].type == TOK_DIRECTIVE) {
		struct directive d;

		parse_directive(src, &a.toks[i], &d);
		if (d.kind == DIR_IFNDEF)
			guard_open = i;
	}
	for (i = 0; i < a.ntoks; i++) {
		struct directive d;

		if (a.toks[i].type != TOK_DIRECTIVE) {
			depth[i] = (unsigned char)level;
			continue;
		}
		parse_directive(src, &a.toks[i], &d);
		switch (d.kind) {
		case DIR_IF:
		case DIR_IFDEF:
		case DIR_IFNDEF:
			depth[i] = (unsigned char)level;
			/* depth is one byte per token; 255 nested #ifs is enough */
			if (level < 255)
				level++;
			break;
		case DIR_ENDIF:
			if (level > 0)
				level--;
			depth[i] = (unsigned char)level;
			if (guard_open >= 0 && guard_close < 0 && level == 0 &&
			    i > guard_open)
				guard_close = i;
			break;
		default:
			depth[i] = (unsigned char)level;
			break;
		}
	}
	/* An include guard is only an include guard if nothing follows it. */
	if (guard_close > guard_open) {
		for (i = guard_close + 1; i < a.ntoks; i++) {
			if (a.toks[i].type != TOK_COMMENT &&
			    a.toks[i].type != TOK_EOF) {
				guard_close = -1;
				break;
			}
		}
	} else {
		guard_close = -1;
	}

	stmt = db_lookup_symbol(db, "statement expression");
	for (i = 0; i < a.ntoks; i++) {
		enum tok_type type = a.toks[i].type;
		const struct iface *ifc;
		struct directive d;
		int n, p, open = -1, close;

		if (type == TOK_EOF)
			break;
		if (type == TOK_COMMENT)
			continue;
		if (type == TOK_DIRECTIVE) {
			parse_directive(src, &a.toks[i], &d);
			if (d.kind == DIR_DEFINE) {
				strset_add(&shadow, d.name);
			} else if (d.kind == DIR_UNDEF) {
				strset_del(&shadow, d.name);
			} else if (d.kind == DIR_INCLUDE && d.system) {
				ifc = db_lookup_header(db, d.name);
				if (ifc)
					add_finding(&a, &cap, ifc, d.name,
						    &a.toks[i], i, -1);
			}
			continue;
		}
		if (tok_eq_str(src, &a.toks[i], "(")) {
			n = next_code(a.toks, a.ntoks, i);
			if (stmt && tok_eq_str(src, &a.toks[n], "{"))
				add_finding(&a, &cap, stmt, "statement expression",
					    &a.toks[i], i, -1);
			continue;
		}
		if (type != TOK_IDENT)
			continue;
		if (!tok_copy(src, &a.toks[i], name, sizeof(name)))
			continue;
		if (strset_has(&local, name) || strset_has(&shadow, name))
			continue;
		ifc = db_lookup_symbol(db, name);
		if (!ifc)
			continue;
		p = prev_code(a.toks, i);
		/* foo.asprintf and p->asprintf aren't uses of the interface */
		if (p >= 0 && (tok_eq_str(src, &a.toks[p], ".") ||
			       tok_eq_str(src, &a.toks[p], "->")))
			continue;

		switch (ifc->kind) {
		case IF_FUNCTION:
		case IF_BUILTIN:
		case IF_EXTENSION:
			if (is_call(src, a.toks, a.ntoks, i, &open)) {
				close = match_paren(src, a.toks, a.ntoks, open);
				add_finding(&a, &cap, ifc, name, &a.toks[i], i,
					    close >= 0 ? close + 1 : -1);
			} else if (ifc->kind != IF_EXTENSION && p >= 0 &&
				   tok_eq_str(src, &a.toks[p], "&")) {
				add_finding(&a, &cap, ifc, name, &a.toks[i], i, -1);
			}
			break;
		case IF_KEYWORD:
		case IF_VARIABLE:
			add_finding(&a, &cap, ifc, name, &a.toks[i], i, -1);
			break;
		default:
			break;
		}
	}

	for (i = 0; i < a.nfindings; i++) {
		struct finding *f = &a.findings[i];
		int d = depth[f->tok];

		if (guard_close > guard_open && f->tok > guard_open &&
		    f->tok < guard_close)
			d--; /* guard itself isn't a conditional region */
		f->conditional = d > 0;
	}

	free(depth);
	strset_free(&local);
	strset_free(&shadow);
	*out = a;
	return 0;
}

void analysis_free(struct analysis *a)
{
	int i;

	for (i = 0; i < a->nfindings; i++)
		free(a->findings[i].name);
	free(a->findings);
	free(a->toks);
	memset(a, 0, sizeof(*a));
}
