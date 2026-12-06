#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int is_prime(unsigned long long number)
{
    if (number < 4) {
        return number >= 2;
    }
    if (number % 2 == 0 || number % 3 == 0) {
        return 0;
    }

    /* Check factors of the form 6k - 1 or 6k + 1. Division avoids overflow. */
    for (unsigned long long divisor = 5; divisor <= number / divisor; divisor += 6) {
        if (number % divisor == 0 || number % (divisor + 2) == 0) {
            return 0;
        }
    }

    return 1;
}

int main(void)
{
    char input[128];
    char *end;
    unsigned long long value;

    while (1) {
        printf("Enter a positive integer (1 to %llu): ", ULLONG_MAX);
        fflush(stdout);

        if (fgets(input, sizeof(input), stdin) == NULL) {
            return 0;
        }

        /* Discard an input line that is too long. */
        if (strchr(input, '\n') == NULL && !feof(stdin)) {
            int ch;
            while ((ch = getchar()) != '\n' && ch != EOF) {
            }
            puts("Invalid input. Please enter a positive integer.");
            continue;
        }

        const char *start = input;
        while (isspace((unsigned char)*start)) {
            start++;
        }

        errno = 0;
        value = strtoull(start, &end, 10);

        /* strtoull also accepts a minus sign. */
        if (end != start && *start != '-') {
            while (isspace((unsigned char)*end)) {
                end++;
            }
            if (errno != ERANGE && *end == '\0' && value > 0) {
                break;
            }
        }

        puts("Invalid input. Please enter a positive integer.");
    }

    if (is_prime(value)) {
        printf("%llu is a prime number.\n", value);
    } else {
        printf("%llu is not a prime number.\n", value);
    }

    return 0;
}
