/*
 * Copyright ©2025 Chris Thachuk & Naomi Alterman.  All rights reserved.
 * Permission is hereby granted to students registered for University of
 * Washington CSE 333 for use solely during Autumn Quarter 2025 for
 * purposes of the course.  No other use, copying, distribution, or
 * modification is permitted without prior written consent. Copyrights
 * for third-party components of this work must be honored.  Instructors
 * interested in reusing these course materials should contact the
 * author.
 */

// Feature test macro for strtok_r (c.f., Linux Programming Interface p. 63)
#define _XOPEN_SOURCE 600

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <ctype.h>

#include "libhw1/CSE333.h"
#include "./CrawlFileTree.h"
#include "./DocTable.h"
#include "./MemIndex.h"

//////////////////////////////////////////////////////////////////////////////
// Helper function declarations, constants, etc

// Prints the correct usage information for searchshell to stderr and exits
// the program with EXIT_FAILURE status. This function does not return.
static void Usage(void);

/* 
Processes search queries in a loop until EOF is detected.
Repeatedly prompts the user for search queries via stdin, parses each
query into words, searches the inverted index for matching documents,
and prints results sorted by relevance rank. Results show document
paths and their rank scores (number of query word occurrences).
Parameters:
- dt: the DocTable mapping document IDs to file paths
- mi: the MemIndex containing the inverted index for searching
Returns: nothing
*/
static void ProcessQueries(DocTable *dt, MemIndex *mi);

/* 
Reads a single line of input from the specified file stream.
Reads up to 1023 characters from the file, removes any trailing newline,
and returns a dynamically allocated copy of the line. The caller is
responsible for freeing the returned string.
Parameters:
- f: the file stream to read from
- ret_str: output parameter where the allocated string is returned
Returns:
- the length of the line read, or
- -1 on EOF or error
*/
static int GetNextLine(FILE *f, char **ret_str);


//////////////////////////////////////////////////////////////////////////////
// Main
int main(int argc, char **argv) {
  if (argc != 2) {
    Usage();
  }

  // Implement searchshell!  We're giving you very few hints
  // on how to do it, so you'll need to figure out an appropriate
  // decomposition into functions as well as implementing the
  // functions.  There are several major tasks you need to build:
  //
  //  - Crawl from a directory provided by argv[1] to produce and index
  //  - Prompt the user for a query and read the query from stdin, in a loop
  //  - Split a query into words (check out strtok_r)
  //  - Process a query against the index and print out the results
  //
  // When searchshell detects end-of-file on stdin (cntrl-D from the
  // keyboard), searchshell should free all dynamically allocated
  // memory and any other allocated resources and then exit.
  //
  // Note that you should make sure the fomatting of your
  // searchshell output exactly matches our solution binaries
  // to get full points on this part.
  DocTable *dt = NULL;
  MemIndex *mi = NULL;

  printf("Indexing '%s'\n", argv[1]);

  if (!CrawlFileTree(argv[1], &dt, &mi)) {
    fprintf(stderr, "Failed to crawl directory: %s\n", argv[1]);
    return EXIT_FAILURE;
  }

  ProcessQueries(dt, mi);

  printf("shutting down...\n");
  MemIndex_Free(mi);
  DocTable_Free(dt);

  return EXIT_SUCCESS;
}


//////////////////////////////////////////////////////////////////////////////
// Helper function definitions

static void Usage(void) {
  fprintf(stderr, "Usage: ./searchshell <docroot>\n");
  fprintf(stderr,
          "where <docroot> is an absolute or relative " \
          "path to a directory to build an index under.\n");
  exit(EXIT_FAILURE);
}

static void ProcessQueries(DocTable *dt, MemIndex *mi) {
  while (1) {
    char *query_line = NULL;
    char *query_words[128];
    int num_words = 0;

    printf("enter query:\n");

    if (GetNextLine(stdin, &query_line) == -1) {
      break;
    }

    char *saveptr;
    char *word = strtok_r(query_line, " \t", &saveptr);

    while (word != NULL && num_words < 128) {
      for (int i = 0; word[i] != '\0'; i++) {
        word[i] = tolower(word[i]);
      }
      query_words[num_words++] = word;
      word = strtok_r(NULL, " \t", &saveptr);
    }

    if (num_words == 0) {
      free(query_line);
      continue;
    }

    LinkedList *results = MemIndex_Search(mi, query_words, num_words);
    if (results == NULL || LinkedList_NumElements(results) == 0) {
      printf("  [no results]\n");
      if (results != NULL) {
        LinkedList_Free(results, (LLPayloadFreeFnPtr)free);
      }
    } else {
      LLIterator *it = LLIterator_Allocate(results);
      Verify333(it != NULL);

      while (LLIterator_IsValid(it)) {
        SearchResult *sr;
        LLIterator_Get(it, (LLPayload_t*)&sr);
        char *doc_name = DocTable_GetDocName(dt, sr->doc_id);
        printf("  %s (%d)\n", doc_name, sr->rank);
        LLIterator_Next(it);
      }

      LLIterator_Free(it);
      LinkedList_Free(results, (LLPayloadFreeFnPtr)free);
    }

    free(query_line);
  }
}

static int GetNextLine(FILE *f, char **ret_str) {
  char buf[1024];

  if (fgets(buf, sizeof(buf), f) == NULL) {
    *ret_str = NULL;
    return -1;
  }

  int len = strlen(buf);

  if (len > 0 && buf[len - 1] == '\n') {
    buf[len - 1] = '\0';
    len--;
  }

  *ret_str = (char*)malloc(len + 1);
  if (*ret_str == NULL) {
    return -1;
  }
  snprintf(*ret_str, len + 1, "%s", buf);

  return len;
}
