#include "shm_chat.h"
#include "test_support.h"

#include <errno.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static void assert_received_message(shm_chat_handle_t *h, chat_role_t receiver, chat_role_t expected_sender,
                                    const char *expected_text)
{
    chat_message_t msg;
    TEST_ASSERT(shm_chat_recv(h, receiver, &msg, 200) == 1);
    TEST_ASSERT(msg.sender == expected_sender);
    TEST_ASSERT(strcmp(msg.text, expected_text) == 0);
}

static void assert_recv_times_out_when_empty(shm_chat_handle_t *h, chat_role_t receiver)
{
    chat_message_t msg;
    TEST_ASSERT(shm_chat_recv(h, receiver, &msg, 50) == 0);
}

static void test_create_send_recv_both_directions(void)
{
    const char *name = "/os_lab6_test_dir";
    shm_chat_handle_t h;
    TEST_ASSERT(shm_chat_create(&h, name) == 0);

    TEST_ASSERT(shm_chat_send(&h, CHAT_ROLE_PARENT, "Hello child") == 0);
    TEST_ASSERT(shm_chat_send(&h, CHAT_ROLE_CHILD, "Hello parent") == 0);

    assert_received_message(&h, CHAT_ROLE_CHILD, CHAT_ROLE_PARENT, "Hello child");
    assert_received_message(&h, CHAT_ROLE_PARENT, CHAT_ROLE_CHILD, "Hello parent");
    assert_recv_times_out_when_empty(&h, CHAT_ROLE_CHILD);

    TEST_ASSERT(shm_chat_close(&h) == 0);
}

static void assert_invalid_args_and_lengths(shm_chat_handle_t *h)
{
    TEST_ASSERT(shm_chat_send(h, CHAT_ROLE_PARENT, "") != 0);
    TEST_ASSERT(errno == EINVAL);

    char too_long[SHM_CHAT_MSG_MAX + 16U];
    memset(too_long, 'a', sizeof(too_long) - 1U);
    too_long[sizeof(too_long) - 1U] = '\0';
    TEST_ASSERT(shm_chat_send(h, CHAT_ROLE_PARENT, too_long) != 0);
    TEST_ASSERT(errno == EMSGSIZE);
}

static void assert_queue_overflow(shm_chat_handle_t *h)
{
    for (size_t i = 0; i < SHM_CHAT_QUEUE_CAP; ++i) {
        TEST_ASSERT(shm_chat_send(h, CHAT_ROLE_PARENT, "ping") == 0);
    }
    TEST_ASSERT(shm_chat_send(h, CHAT_ROLE_PARENT, "overflow") != 0);
    TEST_ASSERT(errno == ENOSPC);
}

static void assert_stop_and_drain(shm_chat_handle_t *h)
{
    TEST_ASSERT(shm_chat_request_stop(h) == 0);
    bool stopped = false;
    TEST_ASSERT(shm_chat_is_stopped(h, &stopped) == 0);
    TEST_ASSERT(stopped);

    chat_message_t msg;
    TEST_ASSERT(shm_chat_recv(h, CHAT_ROLE_CHILD, &msg, 100) == 1);
}

static void test_edge_cases_and_errors(void)
{
    const char *name = "/os_lab6_test_err";
    shm_chat_handle_t h;

    TEST_ASSERT(shm_chat_create(&h, "no_leading_slash") != 0);
    TEST_ASSERT(errno == EINVAL);

    TEST_ASSERT(shm_chat_create(&h, name) == 0);
    assert_invalid_args_and_lengths(&h);
    assert_queue_overflow(&h);
    assert_stop_and_drain(&h);
    TEST_ASSERT(shm_chat_close(&h) == 0);
}

static int run_fork_child(const char *name)
{
    shm_chat_handle_t child_h;
    if (shm_chat_open(&child_h, name) != 0) {
        return 2;
    }

    chat_message_t incoming;
    int rc = shm_chat_recv(&child_h, CHAT_ROLE_CHILD, &incoming, 2000);
    if (rc != 1 || strcmp(incoming.text, "From parent via shm") != 0) {
        fprintf(stderr, "child err at 3: errno=%d (%s)\n", errno, strerror(errno));
        (void)shm_chat_close(&child_h);
        return 3;
    }

    if (shm_chat_send(&child_h, CHAT_ROLE_CHILD, "Reply from child") != 0) {
        (void)shm_chat_close(&child_h);
        return 4;
    }

    (void)shm_chat_close(&child_h);
    return 0;
}

static void wait_and_verify_child(shm_chat_handle_t *parent_h, pid_t pid)
{
    chat_message_t reply;
    int recv_rc = shm_chat_recv(parent_h, CHAT_ROLE_PARENT, &reply, 2000);
    if (recv_rc != 1) {
        fprintf(stderr, "parent recv_rc=%d, errno=%d (%s)\n", recv_rc, errno, strerror(errno));
        TEST_ASSERT(recv_rc == 1);
    }
    TEST_ASSERT(strcmp(reply.text, "Reply from child") == 0);

    int status = 0;
    TEST_ASSERT(waitpid(pid, &status, 0) == pid);
    TEST_ASSERT(WIFEXITED(status));
    TEST_ASSERT(WEXITSTATUS(status) == 0);
}

static void test_fork_ipc_exchange(void)
{
    const char *name = "/os_lab6_test_fork";
    shm_chat_handle_t parent_h;
    TEST_ASSERT(shm_chat_create(&parent_h, name) == 0);

    pid_t pid = fork();
    TEST_ASSERT(pid >= 0);

    if (pid == 0) {
        _exit(run_fork_child(name));
    }

    TEST_ASSERT(shm_chat_send(&parent_h, CHAT_ROLE_PARENT, "From parent via shm") == 0);
    wait_and_verify_child(&parent_h, pid);
    TEST_ASSERT(shm_chat_close(&parent_h) == 0);
}

int main(void)
{
    test_create_send_recv_both_directions();
    test_edge_cases_and_errors();
    test_fork_ipc_exchange();
    printf("All shm_chat tests passed.\n");
    return 0;
}
