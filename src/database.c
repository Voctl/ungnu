/* database.c - interface database loader.
 * See LICENSE file for copyright and license details.
 */
#define _POSIX_C_SOURCE 200809L

#include "ungnu.h"
#include <ctype.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>

#ifndef UNGNU_DATADIR
#define UNGNU_DATADIR "/usr/local/share/ungnu"
#endif

static const char *const kind_names[] = {
	"function", "builtin", "extension", "keyword", "variable", "syntax",
	"header", "header-prefix"
};

static const char *const origin_names[] = {
	"GNU", "Linux", "compiler", "POSIX", "BSD", "ISO"
};

static const char *const safety_names[] = {
	"none", "manual", "unsafe", "auto"
};

static char *trim(char *s)
{
	size_t n;

	while (isspace((unsigned char)*s))
		s++;
	n = strlen(s);
	while (n > 0 && isspace((unsigned char)s[n - 1]))
		s[--n] = '\0';
	return s;
}

static int find_name(const char *const *names, size_t n, const char *s, int *out)
{
	size_t i;

	for (i = 0; i < n; i++) {
		if (strcmp(names[i], s) == 0) {
			*out = (int)i;
			return 0;
		}
	}
	return -1;
}

/* $UNGNU_DB first, then ./data/interfaces, then the compiled-in path */
static const char *default_path(char *buf, size_t sz)
{
	const char *env = getenv("UNGNU_DB");
	FILE *f;

	if (env && *env)
		return env;
	f = fopen("data/interfaces", "r");
	if (f) {
		fclose(f);
		return "data/interfaces";
	}
	snprintf(buf, sz, "%s/interfaces", UNGNU_DATADIR);
	return buf;
}

int db_load(const char *path, struct db *db, char *err, size_t errsz)
{
	char pathbuf[1024];
	char *line = NULL;
	size_t linesz = 0;
	FILE *f;
	int lineno = 0;

	db->items = NULL;
	db->n = 0;
	if (!path)
		path = default_path(pathbuf, sizeof(pathbuf));
	f = fopen(path, "r");
	if (!f) {
		snprintf(err, errsz, "cannot open interface database %s: %s", path,
			 strerror(errno));
		return -1;
	}

	for (;;) {
		ssize_t got = getline(&line, &linesz, f);
		char *fields[8];
		char *p, *nl;
		struct iface ifc;
		int i;

		if (got < 0) {
			if (ferror(f)) {
				snprintf(err, errsz, "%s: read error: %s", path,
					 strerror(errno));
				goto fail;
			}
			break;
		}
		lineno++;
		nl = strchr(line, '\n');
		if (nl)
			*nl = '\0';
		p = trim(line);
		if (*p == '\0' || *p == '#')
			continue;

		fields[0] = p;
		for (i = 1; i < 8; i++) {
			char *sep = strchr(fields[i - 1], '|');

			if (!sep) {
				snprintf(err, errsz, "%s:%d: expected 8 fields", path,
					 lineno);
				goto fail;
			}
			*sep = '\0';
			fields[i] = sep + 1;
			fields[i - 1] = trim(fields[i - 1]);
		}
		fields[7] = trim(fields[7]);
		if (strchr(fields[7], '|')) {
			snprintf(err, errsz, "%s:%d: too many fields", path, lineno);
			goto fail;
		}

		memset(&ifc, 0, sizeof(ifc));
		if (*fields[0] == '\0') {
			snprintf(err, errsz, "%s:%d: empty name", path, lineno);
			goto fail;
		}
		if (find_name(kind_names, sizeof(kind_names) / sizeof(kind_names[0]),
			      fields[1], &i) < 0) {
			snprintf(err, errsz, "%s:%d: unknown kind '%s'", path, lineno,
				 fields[1]);
			goto fail;
		}
		ifc.kind = (enum iface_kind)i;
		if (find_name(origin_names,
			      sizeof(origin_names) / sizeof(origin_names[0]),
			      fields[2], &i) < 0) {
			snprintf(err, errsz, "%s:%d: unknown origin '%s'", path, lineno,
				 fields[2]);
			goto fail;
		}
		ifc.origin = (enum iface_origin)i;
		if (find_name(safety_names,
			      sizeof(safety_names) / sizeof(safety_names[0]),
			      fields[6], &i) < 0) {
			snprintf(err, errsz, "%s:%d: unknown safety '%s'", path, lineno,
				 fields[6]);
			goto fail;
		}
		ifc.safety = (enum iface_safety)i;
		if (*fields[3] == '\0' || *fields[4] == '\0') {
			snprintf(err, errsz, "%s:%d: missing standard or availability",
				 path, lineno);
			goto fail;
		}
		for (i = 0; i < db->n; i++) {
			if (strcmp(db->items[i].name, fields[0]) == 0 &&
				db->items[i].kind == ifc.kind &&
				db->items[i].origin == ifc.origin) {
				snprintf(err, errsz,
					 "%s:%d: duplicate interface '%s'", path,
					 lineno, fields[0]);
				goto fail;
			}
		}

		ifc.name = xstrdup(fields[0]);
		ifc.standard = xstrdup(fields[3]);
		ifc.availability = xstrdup(fields[4]);
		ifc.suggestion = xstrdup(fields[5]);
		ifc.notes = xstrdup(fields[7]);
		db->items = xrealloc(db->items,
				     (size_t)(db->n + 1) * sizeof(*db->items));
		db->items[db->n++] = ifc;
	}

	free(line);
	fclose(f);
	return 0;

fail:
	free(line);
	fclose(f);
	db_free(db);
	return -1;
}

static void free_iface(struct iface *ifc)
{
	free(ifc->name);
	free(ifc->standard);
	free(ifc->availability);
	free(ifc->suggestion);
	free(ifc->notes);
}

void db_free(struct db *db)
{
	int i;

	for (i = 0; i < db->n; i++)
		free_iface(&db->items[i]);
	free(db->items);
	db->items = NULL;
	db->n = 0;
}

static int is_header_kind(enum iface_kind k)
{
	return k == IF_HEADER || k == IF_HEADER_PREFIX;
}

const struct iface *db_lookup_symbol(const struct db *db, const char *name)
{
	int i;

	for (i = 0; i < db->n; i++) {
		const struct iface *ifc = &db->items[i];

		if (!is_header_kind(ifc->kind) && strcmp(ifc->name, name) == 0)
			return ifc;
	}
	return NULL;
}

const struct iface *db_lookup_header(const struct db *db, const char *name)
{
	int i;

	for (i = 0; i < db->n; i++) {
		const struct iface *ifc = &db->items[i];

		if (ifc->kind == IF_HEADER && strcmp(ifc->name, name) == 0)
			return ifc;
	}
	for (i = 0; i < db->n; i++) {
		const struct iface *ifc = &db->items[i];
		size_t n;

		if (ifc->kind != IF_HEADER_PREFIX)
			continue;
		n = strlen(ifc->name);
		if (n > 0 && ifc->name[n - 1] == '/' && strncmp(ifc->name, name, n) == 0)
			return ifc;
	}
	return NULL;
}

int iface_is_issue(const struct iface *ifc)
{
	if (ifc->origin == ORIGIN_POSIX || ifc->origin == ORIGIN_ISO)
		return 0;
	/* getline is GNU origin but POSIX now, so the standard string wins */
	if (strncmp(ifc->standard, "POSIX", 5) == 0)
		return 0;
	return 1;
}
