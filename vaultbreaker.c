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
static void start_round(Round *r, const Difficulty *d) {
    r->digit_max = d->digit_max;
    r->attempts_left = d->attempts;
    r->hints_used = 0;

    for (int i = 0; i < CODE_LEN; i++) {
        r->code[i] = (rand() % d->digit_max) + 1;
        r->revealed[i] = 0;
    }
}

static void random_event(Round *r) {
    const int roll = rand() % 4;

    switch (roll) {
        case 1: {
            int pos = rand() % CODE_LEN;
            r->revealed[pos] = 1;
            printf(CYAN "EVENT - Lucky break!" RESET " A guard drops a note: digit %d is %d.\n",
                   pos + 1, r->code[pos]);
            break;
        }
        case 2:
            if (r->attempts_left > 1) {
                r->attempts_left--;
                printf(RED "EVENT - Alarm triggered!" RESET " You lose 1 attempt.\n");
            } else {
                printf(GREY "EVENT - The vault is quiet. No surprises." RESET "\n");
            }
            break;
        case 3:
            r->attempts_left++;
            printf(GREEN "EVENT - The guards are asleep!" RESET " You gain 1 extra attempt.\n");
            break;
        default:
            printf(GREY "EVENT - The vault is quiet. No surprises." RESET "\n");
            break;
    }
}

static int give_hint(Round *r) {
    int hidden_idx[CODE_LEN];
    int hidden_cnt = 0;

    for (int i = 0; i < CODE_LEN; i++) {
        if (!r->revealed[i]) {
            hidden_idx[hidden_cnt++] = i;
        }
    }
    if (hidden_cnt == 0) {
        printf("You already know every digit!\n");
        return 0;
    }

    int slot = hidden_idx[rand() % hidden_cnt];
    r->revealed[slot] = 1;
    r->hints_used++;
    printf(CYAN "Hint:" RESET " digit %d is %d. (Costs %d points)\n",
           slot + 1, r->code[slot], HINT_COST);
    return 1;
}

static void show_known(const Round *r) {
    printf("Known digits: [");
    for (int i = 0; i < CODE_LEN; i++) {
        if (r->revealed[i]) {
            printf(GREEN " %d" RESET, r->code[i]);
        } else {
            printf(GREY " ?" RESET);
        }
    }
    printf(" ]\n");
}

static int parse_guess(const char *text, int digit_max, int guess[]) {
    if ((int)strlen(text) != CODE_LEN) {
        return 0;
    }
    for (int i = 0; i < CODE_LEN; i++) {
        if (text[i] < '1' || text[i] > '0' + digit_max) {
            return 0;
        }
        guess[i] = text[i] - '0';
    }
    return 1;
}

static void score_guess(const int code[], const int guess[], int *hot, int *warm) {
    int matched_code[CODE_LEN]  = {0};
    int matched_guess[CODE_LEN] = {0};

    *hot = 0;
    *warm = 0;

    for (int i = 0; i < CODE_LEN; i++) {
        if (guess[i] == code[i]) {
            (*hot)++;
            matched_code[i] = 1;
            matched_guess[i] = 1;
        }
    }

    for (int i = 0; i < CODE_LEN; i++) {
        if (matched_guess[i]) {
            continue;
        }
        for (int j = 0; j < CODE_LEN; j++) {
            if (!matched_code[j] && guess[i] == code[j]) {
                (*warm)++;
                matched_code[j] = 1;
                break;
            }
        }
    }
}
static int play_round(Round *r, int round_no) {
    char line[64];
    int guess[CODE_LEN];
    int hot = 0;
    int warm = 0;

    printf(CYAN "\n=== ROUND %d of %d ===\n" RESET, round_no, ROUNDS);
    random_event(r);

    while (r->attempts_left > 0) {
        printf("\nAttempts left: %d\n", r->attempts_left);
        show_known(r);
        printf("Enter a %d-digit code (digits 1-%d), or H for a hint: ",
               CODE_LEN, r->digit_max);

        if (!read_line(line, sizeof line)) {
            return -1;
        }

        if ((line[0] == 'h' || line[0] == 'H') && line[1] == '\0') {
            give_hint(r);
            continue;
        }

        if (!parse_guess(line, r->digit_max, guess)) {
            printf(YELLOW "Invalid code." RESET " Try again (no attempt used).\n");
            continue;
        }

        score_guess(r->code, guess, &hot, &warm);

        if (hot == CODE_LEN) {
            int points = 50 + r->attempts_left * 25 - r->hints_used * HINT_COST;
            if (points < 0) {
                points = 0;
            }
            printf(GREEN "*** CLICK! The vault opens! +%d points ***\n" RESET, points);
            return points;
        }

        r->attempts_left--;
        printf("  " RED "HOT" RESET "  (right digit, right place) : " RED "%d" RESET "\n", hot);
        printf("  " ORANGE "WARM" RESET " (right digit, wrong place) : " ORANGE "%d" RESET "\n", warm);
    }

    printf(RED "\nThe vault stays locked!" RESET " The code was ");
    for (int i = 0; i < CODE_LEN; i++) {
        printf("%d", r->code[i]);
    }
    printf(".\n");
    return 0;
}

int main(void) {
    const Difficulty levels[3] = {
        {"Easy",   4, 8},
        {"Medium", 6, 7},
        {"Hard",   8, 6}
    };

    srand((unsigned)time(NULL));

    printf(CYAN "==============================\n");
    printf("        VAULT BREAKER\n");
    printf("==============================\n" RESET);
    printf("Crack the %d-digit code in %d rounds.\n", CODE_LEN, ROUNDS);
    printf(RED "HOT" RESET "  = right digit, right place.\n");
    printf(ORANGE "WARM" RESET " = right digit, wrong place.\n");
    printf("Type H for a hint (costs %d points).\n", HINT_COST);

    int best = load_high_score();
    printf("High score: " YELLOW "%d" RESET "\n", best);

    int level = choose_difficulty(levels, 3);
    if (level < 0) {
        return 0;
    }

    int total = 0;
    for (int round_no = 1; round_no <= ROUNDS; round_no++) {
        Round round_state;
        start_round(&round_state, &levels[level]);

        int points = play_round(&round_state, round_no);
        if (points < 0) {
            printf("\nGame ended early.\n");
            return 0;
        }

        total += points;
        printf("Round score: %d | Total: %d\n", points, total);
    }

    printf(CYAN "\n===== GAME OVER =====\n" RESET);
    printf("Final score: " YELLOW "%d" RESET "\n", total);
    if (total > best) {
        printf(GREEN "NEW HIGH SCORE!\n" RESET);
        save_high_score(total);
    } else {
        printf("High score to beat: %d\n", best);
    }
    return 0;
}
