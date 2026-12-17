#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

// │ ├ └ ─

#define STREQ(a, b) strcmp(a, b) == 0

#define perror_exit(msg)    \
    do {                    \
        perror(msg);        \
        exit(EXIT_FAILURE); \
    } while (0)

void indent(unsigned int n) 
{
    for (unsigned int i = 0; i < n; i++)
        printf("│   ");
}

int tree(unsigned int depth) 
{
    struct dirent** entries;
    int             n;
    
    if ((n = scandir(".", &entries, NULL, alphasort)) == -1)
        perror_exit("scandir");

    for (int i = 0; i < n; i++) {
        struct dirent* ent = entries[i];

        if (STREQ(ent->d_name, ".") || STREQ(ent->d_name, ".."))
            continue;
        
        indent(depth);

        if (i + 1 == n) 
            printf("└─ %s\n", ent->d_name);
        else
            printf("├─ %s\n", ent->d_name);

        if (ent->d_type == DT_DIR) {
            chdir(ent->d_name);
            tree(depth + 1);
            chdir("..");
        }
    }

    free(entries);
    return 0;
}

int main(int argc, char** argv) 
{
    if (argc == 1) {
        printf(".\n");
        return tree(0);
    }

    for (int i = 1; i < argc; i++) {
        char* dir = argv[i];

        if (chdir(dir) == -1)
            perror_exit("chdir");

        printf("%s\n", dir);
        tree(0);
        printf("\n");
    }
}