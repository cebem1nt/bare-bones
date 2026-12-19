#include <dirent.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

// │ ├ └ ─

#define DEPTH_MAX 4096
#define STREQ(a, b) strcmp(a, b) == 0

#define perror_exit(msg)    \
    do {                    \
        perror(msg);        \
        exit(EXIT_FAILURE); \
    } while (0)

#define error_exit(...)                   \
    do {                                  \
        fprintf(stderr, __VA_ARGS__);     \
        exit(EXIT_FAILURE);               \
    } while (0)

void indent(unsigned int n, char* indents) 
{
    for (unsigned int i = 0; i < n; i++) {
        if (indents[i] == 0)
            printf("    ");
        else
            printf("│   ");
    }
}

int sort(const struct dirent** a, const struct dirent** b) 
{
    if ((*a)->d_type != DT_DIR)
        return -1;

    if ((*b)->d_type != DT_DIR)
        return 1;

    return alphasort(a, b);
}

int tree(unsigned int depth, char* indents) 
{
    struct dirent** entries;
    int             n;

    if (depth >= DEPTH_MAX)
        error_exit("Max depth reached.");
    
    if ((n = scandir(".", &entries, NULL, sort)) == -1)
        return 1;

    for (int i = 0; i < n; i++) {
        struct dirent* ent = entries[i];
        bool is_last = i + 1 == n;

        if (STREQ(ent->d_name, ".") || STREQ(ent->d_name, ".."))
            continue;
        
        indent(depth, indents);

        if (is_last) 
            printf("└─ %s\n", ent->d_name);
        else
            printf("├─ %s\n", ent->d_name);

        if (ent->d_type == DT_DIR) {
            if (is_last)
                indents[depth] = 0;
            else
                indents[depth] = 1;

            if (chdir(ent->d_name) == -1)
                continue;

            tree(depth + 1, indents);
            chdir("..");
        }
    }

    free(entries);
    return 0;
}

int main(int argc, char** argv) 
{
    char indents[DEPTH_MAX];

    if (argc == 1) {
        printf(".\n");
        return tree(0, indents);
    }

    for (int i = 1; i < argc; i++) {
        char* dir = argv[i];

        if (chdir(dir) == -1)
            perror_exit("chdir");

        printf("%s\n", dir);
        tree(0, indents);
        printf("\n");
    }
}