#include "chat_session.h"
#include "shm_chat.h"
#include "test_support.h"

#include <string.h>

static void assert_role_labels(void)
{
    TEST_ASSERT(strcmp(chat_role_label(CHAT_ROLE_PARENT), "PARENT") == 0);
    TEST_ASSERT(strcmp(chat_role_label(CHAT_ROLE_CHILD), "CHILD") == 0);
}

static void assert_quit_stops_session(shm_chat_handle_t *h)
{
    TEST_ASSERT(chat_handle_input_line(h, CHAT_ROLE_CHILD, "/quit\n") == INPUT_ACTION_QUIT);
    bool stopped = false;
    TEST_ASSERT(shm_chat_is_stopped(h, &stopped) == 0);
    TEST_ASSERT(stopped);
}

static void test_formatting_and_commands(void)
{
    assert_role_labels();

    const char *name = "/os_lab6_test_session";
    shm_chat_handle_t h;
    TEST_ASSERT(shm_chat_create(&h, name) == 0);

    TEST_ASSERT(chat_handle_input_line(&h, CHAT_ROLE_PARENT, "\n") == INPUT_ACTION_CONTINUE);
    TEST_ASSERT(chat_handle_input_line(&h, CHAT_ROLE_PARENT, "Hello\n") == INPUT_ACTION_CONTINUE);

    chat_message_t msg;
    TEST_ASSERT(shm_chat_recv(&h, CHAT_ROLE_CHILD, &msg, 100) == 1);

    char formatted[128];
    TEST_ASSERT(chat_format_message(&msg, formatted, sizeof(formatted)) == 0);
    TEST_ASSERT(strcmp(formatted, "[PARENT]: Hello\n") == 0);

    assert_quit_stops_session(&h);
    TEST_ASSERT(shm_chat_close(&h) == 0);
}

int main(void)
{
    test_formatting_and_commands();
    printf("All chat_session tests passed.\n");
    return 0;
}
