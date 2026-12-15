#include <stddef.h>
#include <stdlib.h>
#include <stdio.h>

void* xmalloc(size_t size) {
    void* ptr = malloc(size);
    if(ptr == NULL && size != 0) {
        perror("xmalloc");
        exit(EXIT_FAILURE);
    }
    return ptr;
}

void* xcalloc(size_t nmemb, size_t size) {
    void* ptr = calloc(nmemb, size);
    if(ptr == NULL && nmemb != 0 && size != 0) {
        perror("xcalloc");
        exit(EXIT_FAILURE);
    }
    return ptr;
}

void* xrealloc(void* ptr, size_t size) {
    void* p = realloc(ptr, size);
    if(p == NULL && size != 0) {
        perror("xrealloc");
        exit(EXIT_FAILURE);
    }
    return p;
}