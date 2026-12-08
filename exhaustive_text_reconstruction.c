/*
 * exhaustive_text_reconstruction.c
 *
 * IFQ664 Assignment 1 - Part A
 * Algorithm: Exhaustive search (with branch and bound) for the
 *            Minimum-Size Text Reconstruction from Overlapping Fragments.
 *
 * compile with:
 *   gcc -O2 -Wall -Wextra -o exhaustive_text_reconstruction exhaustive_text_reconstruction.c
 *
 * run with:
 *   ./exhaustive_text_reconstruction <input_file>
 *   ./exhaustive_text_reconstruction -          (reads from standard input)
 *
 * Idea
 * ----
 * 1. Read the fragments, one per line, and ignore blank lines.
 * 2. Remove duplicate fragments and any fragment that is fully contained in
 *    another fragment. This never changes the optimal length, because any
 *    string that holds the bigger fragment automatically holds the smaller one.
 * 3. Work out the overlap between every ordered pair of fragments, i.e. the
 *    longest suffix of fragment i that is also a prefix of fragment j.
 * 4. Try every ordering (permutation) of the remaining fragments using a
 *    depth first search. When fragment j follows fragment i we only append the
 *    part of j that is not already covered by the overlap.
 *    Once no fragment contains another, an optimal answer is always one of
 *    these merged orderings, so checking all orderings guarantees we find it.
 * 5. Branch and bound: if a partial ordering is already longer than the best
 *    complete string found so far, there is no point extending it. We only
 *    cut when the length is strictly greater, so solutions that tie for the
 *    best length are still found.
 * 6. All distinct optimal strings are stored and printed, shortest first.
 *
 * Output goes to stdout (one solution per line). Progress and statistics go
 * to stderr so they do not mix with the solutions.
 */

#define _POSIX_C_SOURCE 200809L   /* needed for getline() and strdup() on Linux */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <sys/types.h>             /* ssize_t */

/* ------------------------------------------------------------------ */
/* Global state                                                       */
/* ------------------------------------------------------------------ */

static int    n = 0;            /* number of fragments kept after cleaning     */
static char **frag = NULL;      /* the fragments themselves                    */
static int   *flen = NULL;      /* length of each fragment                     */
static int  **ov = NULL;        /* ov[i][j] = overlap of end of i with start j */

static int   *order = NULL;     /* the ordering currently being built          */
static bool  *used = NULL;      /* used[i] is true if fragment i is placed     */

static int    best_len = 0;     /* length of the best string found so far      */
static char **solutions = NULL; /* every distinct string with length best_len  */
static int    sol_count = 0;
static int    sol_cap = 0;

static long long nodes_visited = 0;   /* just for the statistics printout      */

/* ------------------------------------------------------------------ */
/* Reading the input                                                  */
/* ------------------------------------------------------------------ */

/* Reads all non-empty lines from file_name ("-" means standard input).
   Returns the number of fragments read and stores them in *out. */
static int read_fragments(const char *file_name, char ***out)
{
    FILE *in = stdin;
    if (strcmp(file_name, "-") != 0)
        in = fopen(file_name, "r");
    if (in == NULL) {
        fprintf(stderr, "Error: file could not be opened for reading: %s\n", file_name);
        return -1;
    }

    int cap = 16, count = 0;
    char **list = malloc(cap * sizeof(char *));
    if (list == NULL) {
        fprintf(stderr, "Error: out of memory\n");
        exit(1);
    }

    char *line = NULL;
    size_t buf_size = 0;
    ssize_t got;

    while ((got = getline(&line, &buf_size, in)) > 0) {
        /* strip the newline / carriage return so Windows files also work */
        while (got > 0 && (line[got - 1] == '\n' || line[got - 1] == '\r')) {
            line[got - 1] = '\0';
            got--;
        }
        if (got == 0)
            continue;               /* skip blank lines, a fragment cannot be empty */

        if (count == cap) {
            cap *= 2;
            list = realloc(list, cap * sizeof(char *));
            if (list == NULL) {
                fprintf(stderr, "Error: out of memory\n");
                exit(1);
            }
        }
        list[count] = strdup(line);
        if (list[count] == NULL) {
            fprintf(stderr, "Error: out of memory\n");
            exit(1);
        }
        count++;
    }

    free(line);
    if (in != stdin)
        fclose(in);

    *out = list;
    return count;
}

/* ------------------------------------------------------------------ */
/* Cleaning the fragment set                                          */
/* ------------------------------------------------------------------ */

/* Keeps only fragments that are not duplicates and not a substring of any
   other fragment. Returns the new count and compacts the array in place. */
static int remove_redundant(char **list, int count)
{
    bool *drop = calloc(count, sizeof(bool));
    if (drop == NULL) {
        fprintf(stderr, "Error: out of memory\n");
        exit(1);
    }

    for (int i = 0; i < count; i++) {
        for (int j = 0; j < count && !drop[i]; j++) {
            if (i == j || drop[j])
                continue;
            if (strstr(list[j], list[i]) != NULL) {
                /* list[i] sits inside list[j]. If they are exactly equal we must
                   keep one copy, so only drop i when it is the later one. */
                if (strlen(list[i]) < strlen(list[j]) || i > j)
                    drop[i] = true;
            }
        }
    }

    int kept = 0;
    for (int i = 0; i < count; i++) {
        if (drop[i])
            free(list[i]);
        else
            list[kept++] = list[i];
    }
    free(drop);
    return kept;
}

/* ------------------------------------------------------------------ */
/* Overlap calculation                                                */
/* ------------------------------------------------------------------ */

/* Longest suffix of a that equals a prefix of b (and is shorter than both,
   which is always true here because neither contains the other). */
static int overlap(const char *a, int la, const char *b, int lb)
{
    int max = (la < lb ? la : lb) - 1;
    for (int k = max; k > 0; k--) {
        if (strncmp(a + (la - k), b, k) == 0)
            return k;
    }
    return 0;
}

static void build_overlap_matrix(void)
{
    ov = malloc(n * sizeof(int *));
    if (ov == NULL) {
        fprintf(stderr, "Error: out of memory\n");
        exit(1);
    }
    for (int i = 0; i < n; i++) {
        ov[i] = calloc(n, sizeof(int));
        if (ov[i] == NULL) {
            fprintf(stderr, "Error: out of memory\n");
            exit(1);
        }
    }
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++)
            if (i != j)
                ov[i][j] = overlap(frag[i], flen[i], frag[j], flen[j]);
}

/* ------------------------------------------------------------------ */
/* Building a string from a complete ordering                         */
/* ------------------------------------------------------------------ */

static char *build_string(void)
{
    char *s = malloc(best_len + 1);
    if (s == NULL) {
        fprintf(stderr, "Error: out of memory\n");
        exit(1);
    }
    int pos = 0;
    memcpy(s, frag[order[0]], flen[order[0]]);
    pos = flen[order[0]];
    for (int k = 1; k < n; k++) {
        int prev = order[k - 1];
        int cur = order[k];
        int skip = ov[prev][cur];
        memcpy(s + pos, frag[cur] + skip, flen[cur] - skip);
        pos += flen[cur] - skip;
    }
    s[pos] = '\0';
    return s;
}

static bool already_stored(const char *s)
{
    for (int i = 0; i < sol_count; i++)
        if (strcmp(solutions[i], s) == 0)
            return true;
    return false;
}

static void clear_solutions(void)
{
    for (int i = 0; i < sol_count; i++)
        free(solutions[i]);
    sol_count = 0;
}

static void store_solution(char *s)
{
    if (sol_count == sol_cap) {
        sol_cap = (sol_cap == 0) ? 8 : sol_cap * 2;
        solutions = realloc(solutions, sol_cap * sizeof(char *));
        if (solutions == NULL) {
            fprintf(stderr, "Error: out of memory\n");
            exit(1);
        }
    }
    solutions[sol_count++] = s;
}

/* ------------------------------------------------------------------ */
/* The exhaustive search                                              */
/* ------------------------------------------------------------------ */

/* depth      = how many fragments are already placed in order[]
   cur_len    = length of the merged string built from those fragments */
static void search(int depth, int cur_len)
{
    nodes_visited++;

    /* Bound: already worse than the best known, so stop. We use > and not >=
       so that other solutions with the same best length are not lost. */
    if (cur_len > best_len)
        return;

    if (depth == n) {
        /* a full ordering, and cur_len <= best_len because of the check above */
        if (cur_len < best_len) {
            /* strictly better than everything so far, so old answers are useless */
            clear_solutions();
            best_len = cur_len;
        }
        char *s = build_string();
        if (already_stored(s)) {
            free(s);
        } else {
            store_solution(s);
        }
        return;
    }

    int last = (depth == 0) ? -1 : order[depth - 1];

    for (int next = 0; next < n; next++) {
        if (used[next])
            continue;

        int added = (last == -1) ? flen[next] : flen[next] - ov[last][next];

        used[next] = true;
        order[depth] = next;
        search(depth + 1, cur_len + added);
        used[next] = false;
    }
}

/* ------------------------------------------------------------------ */
/* Sorting the answers (shortest first)                               */
/* ------------------------------------------------------------------ */

static int compare_solutions(const void *a, const void *b)
{
    const char *sa = *(const char *const *)a;
    const char *sb = *(const char *const *)b;
    size_t la = strlen(sa), lb = strlen(sb);
    if (la != lb)
        return (la < lb) ? -1 : 1;
    return strcmp(sa, sb);          /* same length: alphabetical, so output is stable */
}

/* ------------------------------------------------------------------ */
/* Main                                                               */
/* ------------------------------------------------------------------ */

int main(int argc, char *argv[])
{
    if (argc != 2) {
        fprintf(stderr, "Usage: %s [ <input_file> | - ]\n"
                        " with input_file (or standard input if -) containing "
                        "all string fragments on successive lines\n", argv[0]);
        return 1;
    }

    char **raw = NULL;
    int raw_count = read_fragments(argv[1], &raw);
    if (raw_count < 0)
        return 1;
    if (raw_count == 0) {
        fprintf(stderr, "No fragments found in the input.\n");
        free(raw);
        return 0;                   /* nothing to reconstruct, empty output */
    }

    n = remove_redundant(raw, raw_count);
    frag = raw;
    fprintf(stderr, "Read %d fragment(s), %d left after removing duplicates "
                    "and contained fragments.\n", raw_count, n);

    flen = malloc(n * sizeof(int));
    order = malloc(n * sizeof(int));
    used = calloc(n, sizeof(bool));
    if (flen == NULL || order == NULL || used == NULL) {
        fprintf(stderr, "Error: out of memory\n");
        return 1;
    }
    for (int i = 0; i < n; i++)
        flen[i] = (int)strlen(frag[i]);

    build_overlap_matrix();

    /* Starting bound: the plain concatenation of all fragments is always a
       valid answer, so no optimal answer can be longer than this. */
    best_len = 0;
    for (int i = 0; i < n; i++)
        best_len += flen[i];

    /* The search stores every complete ordering whose length is not above
       best_len, and wipes the stored answers whenever a strictly shorter one
       turns up. Because the starting bound is the plain concatenation, at
       least one ordering always reaches the end. */
    search(0, 0);

    qsort(solutions, sol_count, sizeof(char *), compare_solutions);

    for (int i = 0; i < sol_count; i++)
        puts(solutions[i]);

    fprintf(stderr, "Found %d solution(s) of minimum size %d "
                    "(%lld search nodes visited).\n", sol_count, best_len, nodes_visited);

    /* tidy up */
    for (int i = 0; i < sol_count; i++)
        free(solutions[i]);
    free(solutions);
    for (int i = 0; i < n; i++) {
        free(frag[i]);
        free(ov[i]);
    }
    free(frag);
    free(ov);
    free(flen);
    free(order);
    free(used);
    return 0;
}
