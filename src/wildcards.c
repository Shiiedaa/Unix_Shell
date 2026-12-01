#define _XOPEN_SOURCE 700 // dont really know what it does but we need it for wordexp(), wordfree() etc.

#include <stdlib.h>
#include <string.h>
#include <wordexp.h>

#include "parser.h"
#include "utils.h"
#include "wildcards.h"

#define MAX_WORD_LENGTH 4096

// measure the length of a string and allocate the necessary amount of memory for it so we can copy it
static char *copy_word(const char *src)
{
    size_t length = strnlen(src, MAX_WORD_LENGTH);
    char *copied = xmalloc(length + 1);
    memcpy(copied, src, length);
    copied[length] = '\0';
    return copied;
}

// append a word to the list of words, also check if we need to increase the list size if necessary
static void append_word(char ***list, size_t *words_stored, size_t *size, char *to_store)
{

    if (*words_stored + 2 > *size)
    {
        *size = *size * 2;
        *list = xrealloc(*list, *size * sizeof(char *));
    }
    // format that execvp()
    (*list)[*words_stored] = to_store;
    (*words_stored)++;

    (*list)[*words_stored] = NULL;
}

/*

the shell basically takes whatever is in the command line and converts it to real paths
example :
command -> ls ~/t* $PWD/toto
ls is unchanged
~/t* becomes every matching file in the home directory, e.g. /home/username/t1 /home/username/t2
$PWD/toto becomes the current directory's path followed by /toto
*/

static char **convert_command(char **cmd)
{
    size_t size = 8;
    size_t words_stored = 0;
    char **list = xmalloc(size * sizeof(char *));
    list[0] = NULL;

    for (int i = 0; cmd[i] != NULL; i++)
    {

        if (cmd[i][0] != '\0' && strspn(cmd[i], " \t") == strlen(cmd[i]))
        {
            append_word(&list, &words_stored, &size, cmd[i]);
            continue;
        }
        wordexp_t we;

        if (wordexp(cmd[i], &we, WRDE_NOCMD) == 0)
        {
            // loop over the expanded words and append them to the list
            for (size_t j = 0; j < we.we_wordc; j++)
            {
                append_word(&list, &words_stored, &size, copy_word(we.we_wordv[j]));
            }
            wordfree(&we);
            free(cmd[i]);
        }
        else
        {
            // not converted, just append the original word to the list
            append_word(&list, &words_stored, &size, cmd[i]);
        }
    }

    free(cmd);
    return list;
}

// replaces each command's word with its converted version
void convert_command_line(struct cmdline *l)
{
    for (int i = 0; l->seq[i] != 0; i++)
    {
        l->seq[i] = convert_command(l->seq[i]);
    }
}