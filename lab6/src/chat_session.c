#include "chat_session.h"

#include <errno.h>
#include <string.h>

const char *chat_role_label(chat_role_t role) {
    if (role == CHAT_ROLE_PARENT) {
        return "PARENT";
    }
    if (role == CHAT_ROLE_CHILD) {
        return "CHILD";
    }
    return "UNKNOWN";
}

int chat_format_message(const chat_message_t *msg, char *buf, size_t buf_size) {
    if (msg == NULL || buf == NULL || buf_size == 0U) {
        errno = EINVAL;
        return -1;
    }

    const char *who = chat_role_label(msg->sender);
    int written = snprintf(buf, buf_size, "[%s]: %s\n", who, msg->text);
    if (written < 0 || (size_t)written >= buf_size) {
        errno = ENOBUFS;
        return -1;
    }
    return 0;
}

input_action_t chat_handle_input_line(shm_chat_handle_t *handle, chat_role_t sender,
                                      const char *raw_line) {
    if (handle == NULL || raw_line == NULL) {
        errno = EINVAL;
        return INPUT_ACTION_ERROR;
    }

    char clean[SHM_CHAT_MSG_MAX + 2U];
    size_t len = strlen(raw_line);
    if (len >= sizeof(clean)) {
        errno = EMSGSIZE;
        return INPUT_ACTION_ERROR;
    }

    memcpy(clean, raw_line, len + 1U);
    while (len > 0U && (clean[len - 1U] == '\n' || clean[len - 1U] == '\r')) {
        clean[len - 1U] = '\0';
        len -= 1U;
    }

    if (len == 0U) {
        return INPUT_ACTION_CONTINUE;
    }

    if (strcmp(clean, "/quit") == 0 || strcmp(clean, "/exit") == 0) {
        (void)shm_chat_request_stop(handle);
        return INPUT_ACTION_QUIT;
    }

    if (shm_chat_send(handle, sender, clean) != 0) {
        return INPUT_ACTION_ERROR;
    }

    return INPUT_ACTION_CONTINUE;
}

int chat_receive_loop(shm_chat_handle_t *handle, chat_role_t receiver, FILE *out_stream) {
    if (handle == NULL || out_stream == NULL) {
        errno = EINVAL;
        return -1;
    }

    while (true) {
        chat_message_t msg;
        int rc = shm_chat_recv(handle, receiver, &msg, 100);
        if (rc < 0) {
            return -1;
        }
        if (rc == 0) {
            bool stopped = false;
            if (shm_chat_is_stopped(handle, &stopped) != 0) {
                return -1;
            }
            if (stopped) {
                return 0;
            }
            continue;
        }

        char line[SHM_CHAT_MSG_MAX + 32U];
        if (chat_format_message(&msg, line, sizeof(line)) == 0) {
            fputs(line, out_stream);
            fflush(out_stream);
        }
    }
}