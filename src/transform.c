/* transform.c - rewriting, diff output and file replacement.
 * See LICENSE file for copyright and license details.
 */
#define _XOPEN_SOURCE 700

#include "ungnu.h"
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

struct cand {
	struct edit e;
	size_t body_start;
	size_t body_end;
	int has_body;
};

static int size_add(size_t a, size_t b, size_t *out)
{
	if (b > (size_t)-1 - a)
		return -1;
	*out = a + b;
	return 0;
}

static int size_sub(size_t a, size_t b, size_t *out)
{
	if (b > a)
		return -1;
	*out = a - b;
	return 0;
}

static int edit_delta(size_t total, size_t oldlen, size_t newlen,
		      size_t *out)
{
	if (newlen >= oldlen)
		return size_add(total, newlen - oldlen, out);
	return size_sub(total, oldlen - newlen, out);
}

/* extra outer parens keep sizeof((long)(x)) the same size as sizeof(call) */
static char *wrap_expect(const char *body, size_t n)
{
	static const char pre[] = "((long)(";
	static const char post[] = "))";
	size_t plen = sizeof(pre) - 1;
	char *s = xmalloc(plen + n + sizeof(post));

	memcpy(s, pre, plen);
	memcpy(s + plen, body, n);
	memcpy(s + plen + n, post, sizeof(post));
	return s;
}

/* Only drop the second argument when it is a plain constant expression.
 * __builtin_expect treats it as a hint, but it is still an ordinary
 * expression, so anything with side effects must be left alone. */
static int const_tokens(const char *src, const struct token *toks, int from,
			int to)
{
	int j, any = 0;

	for (j = from; j < to; j++) {
		enum tok_type type = toks[j].type;

		if (type == TOK_COMMENT || type == TOK_DIRECTIVE)
			continue;
		if (type == TOK_NUMBER || type == TOK_CHAR) {
			any = 1;
			continue;
		}
		if (type == TOK_OP)
			continue;
		if (tok_eq_str(src, &toks[j], "(") || tok_eq_str(src, &toks[j], ")"))
			continue;
		return 0;
	}
	return any;
}

static int make_expect(const char *src, const struct token *toks, int ntok,
		       const struct finding *f, struct cand *out)
{
	int open, close, j, commas = 0, comma = -1, depth = 0;
	size_t bs, be;

	if (f->end_tok <= f->tok)
		return 0;
	open = next_code(toks, ntok, f->tok);
	if (!tok_eq_str(src, &toks[open], "("))
		return 0;
	close = f->end_tok - 1;
	if (!tok_eq_str(src, &toks[close], ")"))
		return 0;
	if (match_paren(src, toks, ntok, open) != close)
		return 0;

	/* only top-level commas count; () [] {} inside the args are skipped */
	for (j = open + 1; j < close; j++) {
		enum tok_type type = toks[j].type;

		if (type == TOK_DIRECTIVE)
			return 0;
		if (type == TOK_COMMENT)
			continue;
		if (tok_eq_str(src, &toks[j], "(") ||
		    tok_eq_str(src, &toks[j], "[") ||
		    tok_eq_str(src, &toks[j], "{")) {
			depth++;
		} else if (tok_eq_str(src, &toks[j], ")") ||
			   tok_eq_str(src, &toks[j], "]") ||
			   tok_eq_str(src, &toks[j], "}")) {
			depth--;
		} else if (depth == 0 && tok_eq_str(src, &toks[j], ",")) {
			commas++;
			if (commas == 1)
				comma = j;
		}
		if (depth < 0)
			return 0;
	}
	if (commas != 1 || !const_tokens(src, toks, comma + 1, close))
		return 0;

	bs = toks[open].start + toks[open].len;
	be = toks[comma].start;
	while (bs < be && isspace((unsigned char)src[bs]))
		bs++;
	while (be > bs && isspace((unsigned char)src[be - 1]))
		be--;
	if (bs == be)
		return 0;

	out->e.start = toks[f->tok].start;
	out->e.end = toks[close].start + toks[close].len;
	out->e.text = wrap_expect(src + bs, be - bs);
	out->body_start = bs;
	out->body_end = be;
	out->has_body = 1;
	return 1;
}

static int cmp_span(const void *pa, const void *pb)
{
	const struct cand *a = pa, *b = pb;
	size_t la = a->e.end - a->e.start, lb = b->e.end - b->e.start;

	if (la != lb)
		return la < lb ? -1 : 1;
	if (a->e.start != b->e.start)
		return a->e.start < b->e.start ? -1 : 1;
	return 0;
}

static int cmp_edit_start(const void *pa, const void *pb)
{
	const struct edit *a = pa, *b = pb;

	if (a->start != b->start)
		return a->start < b->start ? -1 : 1;
	return 0;
}

void build_edits(const char *src, struct analysis *a, struct edits *out)
{
	struct cand *cands = NULL;
	struct edit *acc;
	int *alive, ncand = 0, nacc = 0, i, k;

	out->v = NULL;
	out->n = 0;
	for (i = 0; i < a->nfindings; i++) {
		struct finding *f = &a->findings[i];
		struct cand c;

		f->transform_ok = 0;
		if (f->conditional || !f->ifc || f->ifc->safety != SAFETY_AUTO)
			continue;
		if (strcmp(f->ifc->name, "__builtin_expect") != 0)
			continue;
		if (!make_expect(src, a->toks, a->ntoks, f, &c))
			continue;
		f->transform_ok = 1;
		cands = xrealloc(cands, (size_t)(ncand + 1) * sizeof(*cands));
		cands[ncand++] = c;
	}
	if (ncand == 0)
		return;

	qsort(cands, (size_t)ncand, sizeof(*cands), cmp_span);
	acc = xmalloc((size_t)ncand * sizeof(*acc));
	alive = xmalloc((size_t)ncand * sizeof(*alive));

	/* shortest span first. edits inside this call's first argument get
	 * folded into the replacement text; anything that overlaps in a weird
	 * way kills the outer call so we never produce garbage. */
	for (i = 0; i < ncand; i++) {
		struct cand *c = &cands[i];
		struct edit *inside = NULL;
		int nin = 0, bad = 0;

		for (k = 0; k < nacc; k++) {
			if (!alive[k])
				continue;
			if (acc[k].start < c->e.end && acc[k].end > c->e.start &&
			    (acc[k].start < c->e.start || acc[k].end > c->e.end)) {
				bad = 1;
				break;
			}
		}
		if (bad) {
			free(c->e.text);
			continue;
		}
		for (k = 0; k < nacc; k++) {
			struct edit *e = &acc[k];

			if (!alive[k] || e->start >= c->e.end || e->end <= c->e.start)
				continue;
			alive[k] = 0;
			if (c->has_body && e->start >= c->body_start &&
			    e->end <= c->body_end) {
				inside = xrealloc(inside,
						  (size_t)(nin + 1) * sizeof(*inside));
				inside[nin++] = *e;
			} else {
				free(e->text);
				e->text = NULL;
			}
		}
		if (nin > 0) {
			size_t total = c->body_end - c->body_start;
			size_t pos = c->body_start, o = 0;
			char *body;

			qsort(inside, (size_t)nin, sizeof(*inside), cmp_edit_start);
			for (k = 0; k < nin; k++) {
				size_t next;

				if (edit_delta(total, inside[k].end - inside[k].start,
					      strlen(inside[k].text), &next) < 0) {
					for (k = 0; k < nin; k++)
						free(inside[k].text);
					free(inside);
					free(c->e.text);
					c->e.text = NULL;
					break;
				}
				total = next;
			}
			if (!c->e.text)
				continue;
			body = xmalloc(total + 1);
			for (k = 0; k < nin; k++) {
				size_t n = inside[k].start - pos;
				size_t tn = strlen(inside[k].text);

				memcpy(body + o, src + pos, n);
				o += n;
				memcpy(body + o, inside[k].text, tn);
				o += tn;
				pos = inside[k].end;
			}
			memcpy(body + o, src + pos, c->body_end - pos);
			o += c->body_end - pos;
			body[o] = '\0';
			for (k = 0; k < nin; k++)
				free(inside[k].text);
			free(c->e.text);
			c->e.text = wrap_expect(body, o);
			free(body);
		}
		free(inside);
		acc[nacc] = c->e;
		alive[nacc] = 1;
		nacc++;
	}

	out->v = xmalloc((size_t)nacc * sizeof(*out->v));
	for (k = 0; k < nacc; k++) {
		if (alive[k])
			out->v[out->n++] = acc[k];
	}
	qsort(out->v, (size_t)out->n, sizeof(*out->v), cmp_edit_start);
	free(acc);
	free(alive);
	free(cands);
}

void edits_free(struct edits *e)
{
	int i;

	for (i = 0; i < e->n; i++)
		free(e->v[i].text);
	free(e->v);
	e->v = NULL;
	e->n = 0;
}

char *apply_edits(const char *src, size_t len, const struct edits *e,
		  size_t *outlen)
{
	size_t total = len, pos = 0, o = 0;
	char *dst;
	int i;

	if (outlen)
		*outlen = 0;
	if (!src || !e || e->n < 0 || (e->n > 0 && !e->v))
		return NULL;
	for (i = 0; i < e->n; i++) {
		size_t oldlen, next;

		if (!e->v[i].text || e->v[i].start > e->v[i].end ||
		    e->v[i].end > len || e->v[i].start < pos)
			return NULL;
		oldlen = e->v[i].end - e->v[i].start;
		if (edit_delta(total, oldlen, strlen(e->v[i].text), &next) < 0)
			return NULL;
		total = next;
		pos = e->v[i].end;
	}
	pos = 0;
	if (size_add(total, 1, &total) < 0)
		return NULL;
	dst = xmalloc(total);
	for (i = 0; i < e->n; i++) {
		size_t n = e->v[i].start - pos;
		size_t tn = strlen(e->v[i].text);

		memcpy(dst + o, src + pos, n);
		o += n;
		memcpy(dst + o, e->v[i].text, tn);
		o += tn;
		pos = e->v[i].end;
	}
	memcpy(dst + o, src + pos, len - pos);
	o += len - pos;
	dst[o] = '\0';
	if (outlen)
		*outlen = o;
	return dst;
}

static int write_all(int fd, const char *data, size_t len)
{
	while (len > 0) {
		ssize_t n = write(fd, data, len);

		if (n < 0) {
			if (errno == EINTR)
				continue;
			return -1;
		}
		if (n == 0) {
			errno = EIO;
			return -1;
		}
		data += n;
		len -= (size_t)n;
	}
	return 0;
}

int write_file_atomic(const char *path, const char *data, size_t len,
		      char *err, size_t errsz)
{
	struct stat lst, st;
	char *target = NULL, *tmp = NULL;
	const char *use = path;
	int fd = -1, rc = -1;

	/* follow symlinks, but replace the target so the link stays a link */
	if (lstat(path, &lst) < 0) {
		snprintf(err, errsz, "%s", strerror(errno));
		return -1;
	}
	if (S_ISLNK(lst.st_mode)) {
		target = realpath(path, NULL);
		if (!target) {
			snprintf(err, errsz, "%s", strerror(errno));
			return -1;
		}
		use = target;
	}
	if (stat(use, &st) < 0) {
		snprintf(err, errsz, "%s", strerror(errno));
		free(target);
		return -1;
	}
	if (!S_ISREG(st.st_mode)) {
		snprintf(err, errsz, "not a regular file");
		free(target);
		return -1;
	}

	{
		size_t ulen = strlen(use);

		tmp = xmalloc(ulen + sizeof(".ungnu.XXXXXX"));
		memcpy(tmp, use, ulen);
		memcpy(tmp + ulen, ".ungnu.XXXXXX", sizeof(".ungnu.XXXXXX"));
	}
	/* temp file has to be next to the target for rename(2) to work */
	fd = mkstemp(tmp);
	if (fd < 0) {
		snprintf(err, errsz, "%s", strerror(errno));
		goto out;
	}
	if (fchmod(fd, st.st_mode & 07777) < 0) {
		snprintf(err, errsz, "%s", strerror(errno));
		goto out;
	}
	if (write_all(fd, data, len) < 0) {
		snprintf(err, errsz, "%s", strerror(errno));
		goto out;
	}
	if (fsync(fd) < 0) {
		snprintf(err, errsz, "%s", strerror(errno));
		goto out;
	}
	if (close(fd) < 0) {
		fd = -1;
		snprintf(err, errsz, "%s", strerror(errno));
		goto out;
	}
	fd = -1;
	if (rename(tmp, use) < 0) {
		snprintf(err, errsz, "%s", strerror(errno));
		goto out;
	}
	rc = 0;

out:
	if (fd >= 0)
		close(fd);
	if (rc < 0 && tmp)
		unlink(tmp);
	free(tmp);
	free(target);
	return rc;
}

struct line {
	size_t off;
	size_t len;
	int nl;
};

struct hunk {
	int os, oe;
	int ns, ne;
	int first, last;
};

static struct line *split_lines(const char *s, size_t len, int *nout)
{
	struct line *v = NULL;
	size_t i = 0;
	int n = 0;

	while (i < len) {
		size_t start = i;

		while (i < len && s[i] != '\n')
			i++;
		v = xrealloc(v, (size_t)(n + 1) * sizeof(*v));
		v[n].off = start;
		v[n].len = i - start;
		v[n].nl = i < len;
		n++;
		if (i < len)
			i++;
	}
	*nout = n;
	return v;
}

static int line_of(const struct line *v, int n, size_t off)
{
	int lo = 0, hi = n - 1, ans = 0;

	while (lo <= hi) {
		int mid = lo + (hi - lo) / 2;

		if (v[mid].off <= off) {
			ans = mid;
			lo = mid + 1;
		} else {
			hi = mid - 1;
		}
	}
	return ans;
}

static void print_line(char prefix, const struct line *l, const char *s)
{
	putchar(prefix);
	fwrite(s + l->off, 1, l->len, stdout);
	putchar('\n');
	if (!l->nl)
		fputs("\\ No newline at end of file\n", stdout);
}

void print_diff(const char *path, const char *old, size_t oldlen,
		const char *new, size_t newlen, const struct edits *e)
{
	struct line *ol, *nl;
	struct hunk *h = NULL;
	int *ol0, *ol1, *nl0, *nl1;
	int nold, nnew, nh = 0, i;
	long long shift = 0;

	if (e->n == 0)
		return;
	ol = split_lines(old, oldlen, &nold);
	nl = split_lines(new, newlen, &nnew);
	ol0 = xmalloc((size_t)e->n * sizeof(*ol0));
	ol1 = xmalloc((size_t)e->n * sizeof(*ol1));
	nl0 = xmalloc((size_t)e->n * sizeof(*nl0));
	nl1 = xmalloc((size_t)e->n * sizeof(*nl1));

	/* shift keeps new line numbers aligned after earlier edits changed
	 * the byte length of the file */
	for (i = 0; i < e->n; i++) {
		long long ns = (long long)e->v[i].start + shift;
		long long ne = ns + (long long)strlen(e->v[i].text);

		ol0[i] = line_of(ol, nold, e->v[i].start);
		ol1[i] = line_of(ol, nold, e->v[i].end - 1) + 1;
		nl0[i] = line_of(nl, nnew, (size_t)ns);
		nl1[i] = line_of(nl, nnew, (size_t)(ne - 1)) + 1;
		shift += (long long)strlen(e->v[i].text) -
			 (long long)(e->v[i].end - e->v[i].start);
	}

	for (i = 0; i < e->n; i++) {
		int os = ol0[i] - 3, oe = ol1[i] + 3;
		int ns, ne;

		if (os < 0)
			os = 0;
		if (oe > nold)
			oe = nold;
		ns = nl0[i] - (ol0[i] - os);
		if (ns < 0)
			ns = 0;
		ne = nl1[i] + (oe - ol1[i]);
		if (ne > nnew)
			ne = nnew;
		/* hunks whose 3-line context touches get merged */
		if (nh > 0 && os <= h[nh - 1].oe) {
			if (oe > h[nh - 1].oe)
				h[nh - 1].oe = oe;
			if (ns < h[nh - 1].ns)
				h[nh - 1].ns = ns;
			if (ne > h[nh - 1].ne)
				h[nh - 1].ne = ne;
			h[nh - 1].last = i;
		} else {
			h = xrealloc(h, (size_t)(nh + 1) * sizeof(*h));
			h[nh].os = os;
			h[nh].oe = oe;
			h[nh].ns = ns;
			h[nh].ne = ne;
			h[nh].first = i;
			h[nh].last = i;
			nh++;
		}
	}

	printf("--- a/%s\n+++ b/%s\n", path, path);
	for (i = 0; i < nh; i++) {
		int op = h[i].os, np = h[i].ns, k;

		printf("@@ -%d,%d +%d,%d @@\n", h[i].os + 1, h[i].oe - h[i].os,
		       h[i].ns + 1, h[i].ne - h[i].ns);
		for (k = h[i].first; k <= h[i].last; k++) {
			while (op < ol0[k]) {
				print_line(' ', &ol[op], old);
				op++;
				np++;
			}
			while (op < ol1[k]) {
				print_line('-', &ol[op], old);
				op++;
			}
			while (np < nl1[k]) {
				print_line('+', &nl[np], new);
				np++;
			}
		}
		while (op < h[i].oe) {
			print_line(' ', &ol[op], old);
			op++;
			np++;
		}
	}

	free(ol);
	free(nl);
	free(ol0);
	free(ol1);
	free(nl0);
	free(nl1);
	free(h);
}
