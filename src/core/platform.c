#include "wok/wokBasic.h"

#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <unistd.h>

wok_status wok_file_append_line(const char *path, const char *line,
                                size_t len) {
    int fd;
    char *buffer;
    size_t buffer_len;
    size_t written;
    bool add_newline;

    if (path == NULL || line == NULL) {
        return WOK_ERR_INVALID;
    }
    if (!wok_add_size(len, 1u, &buffer_len)) {
        return WOK_ERR_OVERFLOW;
    }
    buffer = (char *)malloc(buffer_len);
    if (buffer == NULL) {
        return WOK_ERR_OOM;
    }

    add_newline = (len == 0 || line[len - 1] != '\n');
    if (len != 0) {
        size_t i;
        for (i = 0; i < len; ++i) {
            buffer[i] = line[i];
        }
    }
    if (add_newline) {
        buffer[len] = '\n';
        ++len;
    }

    fd = open(path, O_WRONLY | O_CREAT | O_APPEND, 0644);
    if (fd < 0) {
        free(buffer);
        return WOK_ERR_IO;
    }

    written = 0;
    while (written < len) {
        ssize_t n = write(fd, buffer + written, len - written);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            (void)close(fd);
            free(buffer);
            return WOK_ERR_IO;
        }
        if (n == 0) {
            (void)close(fd);
            free(buffer);
            return WOK_ERR_IO;
        }
        written += (size_t)n;
    }

    if (close(fd) != 0) {
        free(buffer);
        return WOK_ERR_IO;
    }
    free(buffer);
    return WOK_OK;
}
