#include <stdio.h>
#include <string.h>
#include <stdlib.h>

/* Program limits, max 500 fragments and max length of 1000  */
#define MAX_FRAGS 500
#define MAX_LEN   1000

/* 3 variables that store input, frags is a table of text. Lens is a list of whole
 numbers storing the length. "n is the count of fragments stored." */
char frags[MAX_FRAGS][MAX_LEN];
int  lens[MAX_FRAGS];
int  n = 0;

/* Those are 4 global variables for the greedy part and the output 
Overlap is a grid of number and the enter for row i, j shows how many characters at the end of fragment i will match
the start of fragment j.
next_frag which fragment comes after each one.
prev_frag which fragment comes before each one. 
result is the final text, combining the fragments */
int  overlap[MAX_FRAGS][MAX_FRAGS];
int  next_frag[MAX_FRAGS];
int  prev_frag[MAX_FRAGS];
char  result[MAX_FRAGS * MAX_LEN];


/* Step 1: load the fragments from the input file into the arrays declared before */
void read_fragments(char *filename)
{
    FILE *f;
    char line[MAX_LEN];
    int i;

    /* open the file and stop the program if it can't be opened */
    f = fopen(filename, "r");
    if (f == NULL) {
        printf("Error: cannot open file\n");
        exit(1);
    }

    while (fgets(line, MAX_LEN, f) != NULL) {
        /* if the line filled all the space and has no newline at the end,
           it was too long for us, and then stop instead of cutting it */
        i = strlen(line);
        if (i == MAX_LEN - 1 && line[i - 1] != '\n') {
            printf("Error: a fragment is too long (max %d characters)\n", MAX_LEN - 2);
            exit(1);
        }
        /* removes the newline characters at the end of the line */
        while (i > 0 && (line[i - 1] == '\n' || line[i - 1] == '\r')) {
            line[i - 1] = '\0' ;
            i--;
        }
        /* skip empty lines */
        if (i == 0) {
            continue;
        }
        /* if the array is already full then stop instead of ignoring the fragment */
        if (n == MAX_FRAGS) {
            printf("Error: too many fragments (max %d)\n", MAX_FRAGS);
            exit(1);
        }
        /* save the fragment and its length */
        strcpy(frags[n], line);
        lens[n] = i;
        n++;
    }

    fclose(f);
}


/* Step 2: sort the fragments with a simple bubble sort.
   The longest go first and if two have the same length, it is sorted
   alphabetically. */
void  sort_fragments(void)
{
    int i, j, k;
    char temp[MAX_LEN];

    for (i = 0; i < n - 1; i++) {
        for (j = 0; j < n - 1 - i; j++) {
            /* To swap the two neighbours if the second one is longer, or the
               same length but earlier alphabetically */
            if (lens[j] < lens[j  + 1] ||
                (lens[j] == lens[j + 1] && strcmp(frags[j], frags[j + 1]) > 0)) {
                strcpy(temp, frags[j]);
                strcpy(frags[j], frags[j + 1]);
                strcpy(frags[j + 1],  temp);
                k = lens[j];
                lens[j] = lens[j + 1];
                lens[j + 1] = k;
            }
        }
    }
}


/* Step 3: remove fragments not needed */
void remove_useless_fragments(void)
{
    int i, k;
    int kept = 0;
    int remove;

    for (i = 0; i < n; i++) {
        remove = 0;
         for (k = 0; k < kept; k++) {
            /* strstr checks if a small string is inside a bigger one
               (it also finds exact duplicates) */
            if (strstr(frags[k], frags[i]) != NULL) {
                remove = 1;
                break;
            }
        }
        /* keep the fragment only if it was not removed */
        if (remove == 0) {
            if (kept != i) {
                strcpy(frags[kept], frags[i]);
            }
            lens[kept] = lens[i];
            kept++;
        }
    }
    n = kept;
}


/* Step 4:  count how many letters at the END of fragment a are the same as
   the START of fragment b. And then try the biggest size first and then go down
   to 1. */
int find_overlap(int a, int b)
{
    int size, start, p,  same;
    int biggest;

    /* the overlap must be shorter than both fragments, so we use the
       shorter one to find the biggest size to test */
    if (lens[a] < lens[b]) {
        biggest = lens[a] - 1;
    } else {
        biggest = lens[b] - 1;
    }

    for (size = biggest;  size > 0; size--) {
        /* Beginning of the end part */
        start = lens[a] - size;
        same = 1;
        /* compare the end of a with the start of b, character by character  */
        for (p = 0; p < size; p++) {
            if (frags[a][start + p] != frags[b][p]) {
                same = 0;
                break;
            }
        }
        if (same == 1) {
            return size;
        }
    }
    return 0;
}


/* Step 5: fill the  overlap table with the overlap of every pair of
   fragments */
void fill_overlap_table(void)
{
    int i, j;
    for (i = 0; i < n; i++) {
        for (j = 0; j < n; j++) {
            if (i == j) {
                overlap[i][j] = 0;
            } else {
                overlap[i][j] = find_overlap(i, j);
            }
        }
    }
}


/* Step 6: greedy part.
   Repeatedly, pick the pair with the biggest overlap that is still
   allowed, and link them (the second one goes right after the first one).
   A pair is allowed only if:
     - the first fragment  has nothing after it yet
     - the second fragment has nothing before it yet
     - link to them does not make a circle                    */
void greedy_link(void)
{
    int i, j, x;
    int best, best_i, best_j;
    int makes_circle;

    /* at the start no fragment is linked to anything */
    for (i = 0; i < n; i++) {
        next_frag[i] = -1;
        prev_frag[i] = -1;
    }

    while (1) {
        best = 0;
        best_i = -1;
        best_j = -1;

        /* look at every pair and  remember the best allowed one.
           It is used ">" and not ">=" meaning the first pair found wins. */
        for (i = 0; i < n; i++) {
            /* skip if this fragment already got something after it */
            if (next_frag[i] != -1) {
                continue;
            }
            for (j = 0; j < n; j++) {
                /* skip if it is the same fragment or j already had
                   something before it */
                if (i == j || prev_frag[j] != -1) {
                    continue;
                }
                /* skip if it isn't better than the best one */
                if (overlap[i][j] <= best) {
                    continue;
                }

                /* check for a circle: follow  the chain that starts at j.
                   If it ends at i, link i to j would close a circle. */
                x = j;
                while (next_frag[x] != -1) {
                    x = next_frag[x];
                }
                makes_circle = (x == i);

                if (makes_circle == 0) {
                    best = overlap[i][j];
                    best_i = i;
                    best_j = j;
         
                }
            }
        }

        /* when no pair was found, there is nothing left to be linked */
        if (best_i == -1) {
            break;
        }
        /* link the best pair */
        next_frag[best_i] = best_j;
        prev_frag[best_j] = best_i;
    }

}


/* Step 7: build the final text.
   Go through every chain from its start and join the fragments, leaving 
   out the part that is shared with the fragment before it */
void build_result(void)
{
    int s, x, p, skip, last;
    int pos = 0;

    for (s = 0; s < n; s++) {
        /* a fragment with nothing before it is the start of a chain */
        if (prev_frag[s] == -1) {
            x = s;

            last = -1;
            while (x != -1) {
                
                if (last == -1) {
                    skip = 0;
                } else {
                    skip = overlap[last][x];
                }
                for (p = skip; p < lens[x]; p++) {
                    result[pos] = frags[x][p];
                    pos++;
                }
                last = x;
                x = next_frag[x];
            }
        }
    }
    result[pos] = '\0';
}


/* This function runs all the steps in sequence */
int main(int argc, char *argv[])
{
    int original_count;

    /* needs 1 input, the file name */
    if (argc != 2) {
        printf("Usage: %s input_file\n", argv[0]);
        return 1;
    }

    read_fragments(argv[1]);
    original_count = n;

    /* Print an empty line and finish, if the file had no fragments */
    if (n == 0) {
        printf("\n");
        return 0;
    }

    sort_fragments();
    remove_useless_fragments();
    fill_overlap_table();
    greedy_link();
    build_result();

    /* print the answer and extra information */
    printf("%s\n", result);
    fprintf(stderr, "fragments %d  (kept %d), length %d\n",
            original_count, n, (int) strlen(result));
    return 0;
}