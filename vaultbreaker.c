#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define CODE_LEN   3
#define ROUNDS     3
#define HINT_COST  20
#define SCORE_FILE "highscore.txt"

/* Terminal styling (compile with -DUSE_COLOR=0 if escape codes misbehave) */
#ifndef USE_COLOR
#define USE_COLOR 1
#endif

#if USE_COLOR
    #define RED     "\033[1;31m"
    #define ORANGE  "\033[1;38;5;208m"
    #define GREEN   "\033[1;32m"
    #define YELLOW  "\033[1;33m"
    #define CYAN    "\033[1;36m"
    #define GREY    "\033[90m"
    #define RESET   "\033[0m"
#else
    #define RED     ""
    #define ORANGE  ""
    #define GREEN   ""
    #define YELLOW  ""
    #define CYAN    ""
    #define GREY    ""
    #define RESET   ""
#endif

typedef struct {
    const char *name;
    int digit_max;   /* valid digits: 1..digit_max */
    int attempts;
} Difficulty;

typedef struct {
    int code[CODE_LEN];
    int revealed[CODE_LEN];
    int attempts_left;
    int hints_used;
    int digit_max;
} Round;

/* Strips trailing newline; returns 0 on EOF. */
static int read_line(char *buf, int size) {
    if (fgets(buf, size, stdin) == NULL) {
        return 0;
    }
    buf[strcspn(buf, "\n")] = '\0';
    return 1;
}

static int load_high_score(void) {
    FILE *fp = fopen(SCORE_FILE, "r");
    int best = 0;
    if (!fp) {
        return 0;
    }
    if (fscanf(fp, "%d", &best) != 1) {
        best = 0;
    }
    fclose(fp);
    return best;
}

static void save_high_score(int score) {
    FILE *fp = fopen(SCORE_FILE, "w");
    if (!fp) {
        printf("(Could not save the high score.)\n");
        return;
    }
    fprintf(fp, "%d\n", score);
    fclose(fp);
}

static int choose_difficulty(const Difficulty levels[], int n) {
    char line[64];
    int choice = 0;

    printf("\nChoose difficulty:\n");
    for (int i = 0; i < n; i++) {
        printf("  %d) %-6s digits 1-%d, %d attempts\n",
               i + 1, levels[i].name, levels[i].digit_max, levels[i].attempts);
    }

    for (;;) {
        printf("Your choice: ");
        if (!read_line(line, sizeof line)) {
            return -1;
        }
        if (sscanf(line, "%d", &choice) == 1 && choice >= 1 && choice <= n) {
            return choice - 1;
        }
        printf("Please enter a number from 1 to %d.\n", n);
    }
}
