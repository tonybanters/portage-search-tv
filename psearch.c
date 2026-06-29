#define _GNU_SOURCE
#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <expat.h>

#define DEFAULT_REPO "/var/db/repos/gentoo"
#define DEFAULT_VDB "/var/db/pkg"

#define BOLD "\033[1m"
#define DIM "\033[2m"
#define RST "\033[0m"
#define GRN "\033[32m"
#define YEL "\033[33m"
#define CYN "\033[36m"

static int g_color = 1;
static const char *c(const char *s) { return g_color ? s : ""; }

static void init_color(void) {
	const char *n = getenv("NO_COLOR");
	if (n && *n)
		g_color = 0;
}

static char *g_repos[64];
static int g_nrepos;

static void parse_repos(void) {
	const char *e = getenv("PSEARCH_REPO");
	char *s = strdup(e && *e ? e : DEFAULT_REPO);
	for (char *tok = strtok(s, ":"); tok && g_nrepos < 64; tok = strtok(NULL, ":"))
		g_repos[g_nrepos++] = tok;
}

static const char *vdb_path(void) {
	const char *v = getenv("PSEARCH_VDB");
	return (v && *v) ? v : DEFAULT_VDB;
}

static int is_dir(const char *path) {
	struct stat st;
	return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

static int split_pn(const char *pf) {
	int len = (int)strlen(pf);
	for (int i = len - 1; i > 0; i--) {
		if (pf[i] != '-')
			continue;
		const char *cand = pf + i + 1;
		if (cand[0] == 'r' && isdigit((unsigned char)cand[1]))
			continue;
		if (isdigit((unsigned char)cand[0]))
			return i;
		break;
	}
	return -1;
}

static int is_live(const char *pvr) { return strstr(pvr, "9999") != NULL; }

static char *read_file(const char *path) {
	FILE *f = fopen(path, "rb");
	if (!f)
		return NULL;
	char *buf = NULL;
	size_t cap = 0, len = 0;
	for (int ch; (ch = fgetc(f)) != EOF;) {
		if (len + 1 >= cap) {
			cap = cap ? cap * 2 : 8192;
			buf = realloc(buf, cap);
		}
		buf[len++] = (char)ch;
	}
	if (buf)
		buf[len] = '\0';
	fclose(f);
	return buf;
}

static char *get_field(const char *buf, const char *key) {
	size_t klen = strlen(key);
	const char *p = buf;
	while (p && *p) {
		if (strncmp(p, key, klen) == 0 && p[klen] == '=') {
			const char *v = p + klen + 1;
			const char *eol = strchr(v, '\n');
			size_t n = eol ? (size_t)(eol - v) : strlen(v);
			char *out = malloc(n + 1);
			memcpy(out, v, n);
			out[n] = '\0';
			return out;
		}
		p = strchr(p, '\n');
		if (p)
			p++;
	}
	return NULL;
}

static void collapse_ws(char *s) {
	char *r = s, *w = s;
	int pending = 0, started = 0;
	for (; *r; r++) {
		if (isspace((unsigned char)*r)) {
			if (started)
				pending = 1;
			continue;
		}
		if (pending) {
			*w++ = ' ';
			pending = 0;
		}
		*w++ = *r;
		started = 1;
	}
	*w = '\0';
}

static void print_wrapped(const char *s, int width) {
	int col = 0;
	const char *p = s;
	while (*p) {
		while (*p == ' ')
			p++;
		const char *start = p;
		while (*p && *p != ' ')
			p++;
		int wlen = (int)(p - start);
		if (wlen == 0)
			break;
		if (col > 0 && col + 1 + wlen > width) {
			putchar('\n');
			col = 0;
		}
		if (col > 0) {
			putchar(' ');
			col++;
		}
		fwrite(start, 1, wlen, stdout);
		col += wlen;
	}
	if (col > 0)
		putchar('\n');
}

static char **g_names;
static size_t g_count, g_cap;

static void push_name(const char *cat, const char *pn, int pnlen) {
	if (g_count == g_cap) {
		g_cap = g_cap ? g_cap * 2 : 4096;
		g_names = realloc(g_names, g_cap * sizeof(*g_names));
		if (!g_names) {
			perror("realloc");
			exit(1);
		}
	}
	int catlen = (int)strlen(cat);
	char *s = malloc(catlen + 1 + pnlen + 1);
	memcpy(s, cat, catlen);
	s[catlen] = '/';
	memcpy(s + catlen + 1, pn, pnlen);
	s[catlen + 1 + pnlen] = '\0';
	g_names[g_count++] = s;
}

static int cmp_str(const void *a, const void *b) {
	return strcmp(*(const char *const *)a, *(const char *const *)b);
}

static void collect_atoms(const char *base) {
	DIR *cats = opendir(base);
	if (!cats)
		return;
	struct dirent *ce;
	while ((ce = readdir(cats))) {
		if (ce->d_name[0] == '.')
			continue;
		char catdir[8192];
		snprintf(catdir, sizeof catdir, "%s/%s", base, ce->d_name);
		if (!is_dir(catdir))
			continue;
		DIR *pkgs = opendir(catdir);
		if (!pkgs)
			continue;
		struct dirent *pe;
		while ((pe = readdir(pkgs))) {
			if (pe->d_name[0] == '.')
				continue;
			int s = split_pn(pe->d_name);
			if (s > 0)
				push_name(ce->d_name, pe->d_name, s);
		}
		closedir(pkgs);
	}
	closedir(cats);
}

static void print_collected(void) {
	qsort(g_names, g_count, sizeof(*g_names), cmp_str);
	const char *prev = "";
	for (size_t i = 0; i < g_count; i++) {
		if (strcmp(prev, g_names[i]) != 0) {
			puts(g_names[i]);
			prev = g_names[i];
		}
	}
}

static int cmd_print(void) {
	for (int ri = 0; ri < g_nrepos; ri++) {
		char mc[4096];
		snprintf(mc, sizeof mc, "%s/metadata/md5-cache", g_repos[ri]);
		collect_atoms(mc);
	}
	print_collected();
	return 0;
}

static int split_atom(const char *atom, char *cat, size_t csz, const char **pn, int *pnlen) {
	const char *slash = strchr(atom, '/');
	if (!slash)
		return -1;
	size_t cl = (size_t)(slash - atom);
	if (cl >= csz)
		return -1;
	memcpy(cat, atom, cl);
	cat[cl] = '\0';
	*pn = slash + 1;
	*pnlen = (int)strlen(*pn);
	return 0;
}

static int find_best(const char *cat, const char *pn, int pnlen, char *best_file,
                     size_t bfsz, char *best_pvr, size_t bpsz, int *best_repo,
                     int *best_live_out) {
	best_file[0] = '\0';
	best_pvr[0] = '\0';
	int best_live = 0;
	*best_repo = -1;
	for (int ri = 0; ri < g_nrepos; ri++) {
		char catdir[4096];
		snprintf(catdir, sizeof catdir, "%s/metadata/md5-cache/%s", g_repos[ri], cat);
		DIR *d = opendir(catdir);
		if (!d)
			continue;
		struct dirent *e;
		while ((e = readdir(d))) {
			if (e->d_name[0] == '.')
				continue;
			int s = split_pn(e->d_name);
			if (s != pnlen || strncmp(e->d_name, pn, pnlen) != 0)
				continue;
			const char *pvr = e->d_name + s + 1;
			int live = is_live(pvr);
			int better = !best_file[0] || (best_live && !live) ||
			             (best_live == live && strverscmp(pvr, best_pvr) > 0);
			if (better) {
				snprintf(best_file, bfsz, "%s/%s", catdir, e->d_name);
				snprintf(best_pvr, bpsz, "%s", pvr);
				best_live = live;
				*best_repo = ri;
			}
		}
		closedir(d);
	}
	if (best_live_out)
		*best_live_out = best_live;
	return best_file[0] ? 0 : -1;
}

typedef struct {
	char name[80];
	char *desc;
} UseFlag;

typedef struct {
	int cap_long;
	int use_ok;
	int cap_flag;
	char *longdesc;
	size_t long_len, long_cap;
	char *fbuf;
	size_t fbuf_len, fbuf_cap;
	char curflag[80];
	UseFlag *flags;
	size_t nflags, fcap;
} MetaParse;

static void buf_append(char **buf, size_t *len, size_t *cap, const char *s, int n) {
	if (*len + (size_t)n + 1 > *cap) {
		while (*len + (size_t)n + 1 > *cap)
			*cap = *cap ? *cap * 2 : 256;
		*buf = realloc(*buf, *cap);
	}
	memcpy(*buf + *len, s, n);
	*len += n;
	(*buf)[*len] = '\0';
}

static const char *attr_get(const char **attr, const char *key) {
	for (int i = 0; attr[i]; i += 2)
		if (strcmp(attr[i], key) == 0)
			return attr[i + 1];
	return NULL;
}

static void XMLCALL on_start(void *ud, const char *el, const char **attr) {
	MetaParse *m = ud;
	if (strcmp(el, "longdescription") == 0) {
		const char *lang = attr_get(attr, "lang");
		if (!lang || strcmp(lang, "en") == 0) {
			m->cap_long = 1;
			m->long_len = 0;
		}
	} else if (strcmp(el, "use") == 0) {
		const char *lang = attr_get(attr, "lang");
		m->use_ok = (!lang || strcmp(lang, "en") == 0);
	} else if (strcmp(el, "flag") == 0 && m->use_ok) {
		const char *name = attr_get(attr, "name");
		if (name) {
			snprintf(m->curflag, sizeof m->curflag, "%s", name);
			m->cap_flag = 1;
			m->fbuf_len = 0;
		}
	}
}

static void XMLCALL on_char(void *ud, const char *s, int len) {
	MetaParse *m = ud;
	if (m->cap_long)
		buf_append(&m->longdesc, &m->long_len, &m->long_cap, s, len);
	else if (m->cap_flag)
		buf_append(&m->fbuf, &m->fbuf_len, &m->fbuf_cap, s, len);
}

static void XMLCALL on_end(void *ud, const char *el) {
	MetaParse *m = ud;
	if (strcmp(el, "longdescription") == 0) {
		m->cap_long = 0;
	} else if (strcmp(el, "use") == 0) {
		m->use_ok = 0;
	} else if (strcmp(el, "flag") == 0 && m->cap_flag) {
		m->cap_flag = 0;
		if (m->nflags == m->fcap) {
			m->fcap = m->fcap ? m->fcap * 2 : 16;
			m->flags = realloc(m->flags, m->fcap * sizeof(*m->flags));
		}
		UseFlag *f = &m->flags[m->nflags++];
		snprintf(f->name, sizeof f->name, "%s", m->curflag);
		f->desc = strdup(m->fbuf ? m->fbuf : "");
		collapse_ws(f->desc);
	}
}

static void parse_metadata(const char *path, MetaParse *m) {
	char *xml = read_file(path);
	if (!xml)
		return;
	XML_Parser p = XML_ParserCreate(NULL);
	XML_SetUserData(p, m);
	XML_SetElementHandler(p, on_start, on_end);
	XML_SetCharacterDataHandler(p, on_char);
	XML_Parse(p, xml, (int)strlen(xml), 1);
	XML_ParserFree(p);
	free(xml);
}

static const char *find_flag(MetaParse *m, const char *name) {
	for (size_t i = 0; i < m->nflags; i++)
		if (strcmp(m->flags[i].name, name) == 0)
			return m->flags[i].desc;
	return NULL;
}

static const char *repo_label(const char *repo, char *out, size_t n) {
	char p[8192];
	snprintf(p, sizeof p, "%s/profiles/repo_name", repo);
	char *r = read_file(p);
	if (r) {
		char *nl = strchr(r, '\n');
		if (nl)
			*nl = '\0';
		snprintf(out, n, "%s", r);
		free(r);
		return out;
	}
	const char *b = strrchr(repo, '/');
	snprintf(out, n, "%s", b ? b + 1 : repo);
	return out;
}

static void emit_field(const char *label, char *val) {
	if (val && *val)
		printf("%s%-9s%s %s\n", c(DIM), label, c(RST), val);
	free(val);
}

static void print_installed(const char *cat, const char *pn, int pnlen) {
	const char *vdb = vdb_path();
	if (!is_dir(vdb))
		return;
	char vdbcat[8192];
	snprintf(vdbcat, sizeof vdbcat, "%s/%s", vdb, cat);
	char joined[1024] = "";
	int n = 0;
	DIR *d = opendir(vdbcat);
	if (d) {
		struct dirent *e;
		while ((e = readdir(d))) {
			if (e->d_name[0] == '.')
				continue;
			int s = split_pn(e->d_name);
			if (s != pnlen || strncmp(e->d_name, pn, pnlen) != 0)
				continue;
			const char *pvr = e->d_name + s + 1;
			int len = (int)strlen(joined);
			snprintf(joined + len, sizeof joined - len, "%s%s", n ? " " : "", pvr);
			n++;
		}
		closedir(d);
	}
	if (n)
		printf("%s%-9s%s %s%s%s\n", c(DIM), "installed", c(RST), c(GRN), joined, c(RST));
	else
		printf("%s%-9s%s %sno%s\n", c(DIM), "installed", c(RST), c(DIM), c(RST));
}

static int cmd_preview(const char *atom) {
	char cat[256];
	const char *pn;
	int pnlen;
	if (split_atom(atom, cat, sizeof cat, &pn, &pnlen)) {
		fprintf(stderr, "psearch: expected <category>/<pkg>, got %s\n", atom);
		return 1;
	}

	char best_file[8192], best_pvr[256];
	int best_live = 0, best_repo = -1;
	if (find_best(cat, pn, pnlen, best_file, sizeof best_file, best_pvr,
	              sizeof best_pvr, &best_repo, &best_live)) {
		fprintf(stderr, "psearch: no versions found for %s\n", atom);
		return 1;
	}

	char *buf = read_file(best_file);
	if (!buf) {
		perror("psearch: read md5-cache");
		return 1;
	}

	MetaParse meta = {0};
	char metapath[8192];
	snprintf(metapath, sizeof metapath, "%s/%s/%s/metadata.xml", g_repos[best_repo], cat, pn);
	parse_metadata(metapath, &meta);

	printf("%s%s%s%s  %s(%s)%s", c(BOLD), c(CYN), atom, c(RST), c(DIM), best_pvr, c(RST));
	if (best_live)
		printf(" %s[live]%s", c(YEL), c(RST));
	putchar('\n');

	char *desc = get_field(buf, "DESCRIPTION");
	if (desc && *desc)
		printf("%s\n", desc);
	free(desc);

	if (g_nrepos > 1) {
		char rl[256];
		printf("%srepo%s      %s\n", c(DIM), c(RST), repo_label(g_repos[best_repo], rl, sizeof rl));
	}

	if (meta.longdesc && *meta.longdesc) {
		collapse_ws(meta.longdesc);
		if (*meta.longdesc) {
			putchar('\n');
			print_wrapped(meta.longdesc, 78);
		}
	}

	putchar('\n');
	print_installed(cat, pn, pnlen);
	emit_field("homepage", get_field(buf, "HOMEPAGE"));
	emit_field("license", get_field(buf, "LICENSE"));
	emit_field("slot", get_field(buf, "SLOT"));
	emit_field("eapi", get_field(buf, "EAPI"));
	emit_field("keywords", get_field(buf, "KEYWORDS"));

	char *iuse = get_field(buf, "IUSE");
	if (iuse && *iuse) {
		printf("\n%suse flags%s\n", c(CYN), c(RST));
		for (char *tok = strtok(iuse, " "); tok; tok = strtok(NULL, " ")) {
			int on = tok[0] == '+';
			const char *name = (tok[0] == '+' || tok[0] == '-') ? tok + 1 : tok;
			const char *fd = find_flag(&meta, name);
			char label[96];
			snprintf(label, sizeof label, "%s%s", on ? "+" : "", name);
			printf("  %s%-24s%s %s\n", on ? c(GRN) : "", label, on ? c(RST) : "", fd ? fd : "");
		}
	}
	free(iuse);
	free(buf);
	return 0;
}

static int cmd_source(const char *atom) {
	char cat[256];
	const char *pn;
	int pnlen;
	if (split_atom(atom, cat, sizeof cat, &pn, &pnlen))
		return 1;
	char file[8192], pvr[256];
	int repo;
	if (find_best(cat, pn, pnlen, file, sizeof file, pvr, sizeof pvr, &repo, NULL) == 0) {
		char rl[256];
		repo_label(g_repos[repo], rl, sizeof rl);
		if (strcmp(rl, "gentoo") == 0) {
			printf("https://gitweb.gentoo.org/repo/gentoo.git/tree/%s/%s\n", cat, pn);
			return 0;
		}
	}
	printf("https://packages.gentoo.org/packages/%s\n", atom);
	return 0;
}

int main(int argc, char **argv) {
	init_color();
	parse_repos();

	if (argc >= 2 && strcmp(argv[1], "print") == 0)
		return cmd_print();
	if (argc >= 3 && strcmp(argv[1], "preview") == 0)
		return cmd_preview(argv[2]);
	if (argc >= 3 && strcmp(argv[1], "source") == 0)
		return cmd_source(argv[2]);

	fprintf(stderr,
	        "usage:\n"
	        "  psearch print             list all <category>/<pkg> atoms\n"
	        "  psearch preview <atom>    render preview for <category>/<pkg>\n"
	        "  psearch source <atom>     print ebuild source URL\n"
	        "\nrepos: %s  (override with $PSEARCH_REPO, ':'-separated)\n"
	        "vdb:   %s  (override with $PSEARCH_VDB)\n",
	        getenv("PSEARCH_REPO") ? getenv("PSEARCH_REPO") : DEFAULT_REPO,
	        vdb_path());
	return 2;
}
