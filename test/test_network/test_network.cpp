#include <string>
#include <unity.h>

#include "network/PlainText.h"
#include "network/SetupDialog.h"
#include "services/AssistantError.h"

void setUp() {}
void tearDown() {}

namespace {

using Action = SetupDialog::Action;
constexpr char kToken[] = "abcdefghijklmnopqrstuvwxyz";

struct Terminal {
    NetworkConfig saved;
    std::string shown;
    SetupDialog dialog{[this](const char* text) { shown += text; }};

    Action type(const std::string& text)
    {
        Action last = Action::None;
        for (char c : text) {
            const Action action = dialog.feed(c, saved);
            last = action != Action::None ? action : last;
        }
        return last;
    }
    bool showed(const char* text) const { return shown.find(text) != std::string::npos; }
};

std::string plain(const char* text, size_t size = 100)
{
    char out[100];
    toPlainText(text, out, size);
    return out;
}

void checkAddress(const char* text, const char* host, uint16_t port)
{
    char foundHost[64] = "old";
    uint16_t foundPort = 1;
    TEST_ASSERT_EQUAL(host != nullptr, parseServerAddress(text, foundHost, foundPort));
    TEST_ASSERT_EQUAL_STRING(host != nullptr ? host : "old", foundHost);
    TEST_ASSERT_EQUAL(host != nullptr ? port : 1, foundPort);
}

}  // namespace

void test_server_addresses()
{
    checkAddress("192.168.1.50:8010", "192.168.1.50", 8010);
    checkAddress("192.168.1.50", "192.168.1.50", 8010);
    checkAddress("http://server.lan:80/", "server.lan", 80);
    checkAddress("https://server.lan", nullptr, 0);
    checkAddress("server:0", nullptr, 0);
    checkAddress("server:70000", nullptr, 0);
    checkAddress("server:", nullptr, 0);
    checkAddress("server:80/path", nullptr, 0);
    checkAddress("two words", nullptr, 0);
    checkAddress("", nullptr, 0);
}

void test_first_setup()
{
    Terminal t;
    t.type("setup\r\nMy Wi-Fi\r\nsecret pass\r\n192.168.1.50:8010\r\n");
    TEST_ASSERT_EQUAL(static_cast<int>(Action::Save), static_cast<int>(t.type(std::string(kToken) + "\r\n")));
    const NetworkConfig& result = t.dialog.result();
    TEST_ASSERT_EQUAL_STRING("My Wi-Fi", result.ssid);
    TEST_ASSERT_EQUAL_STRING("secret pass", result.password);
    TEST_ASSERT_EQUAL_STRING("192.168.1.50", result.host);
    TEST_ASSERT_EQUAL_STRING(kToken, result.token);
    TEST_ASSERT_TRUE(result.complete());
    TEST_ASSERT_FALSE(t.showed("secret pass"));
    TEST_ASSERT_FALSE(t.showed(kToken));
}

void test_enter_keeps_saved_values()
{
    Terminal t;
    strcpy(t.saved.ssid, "home");
    strcpy(t.saved.password, "password1");
    strcpy(t.saved.host, "10.0.0.2");
    t.saved.port = 8010;
    strcpy(t.saved.token, kToken);
    TEST_ASSERT_EQUAL(static_cast<int>(Action::Save), static_cast<int>(t.type("setup\n\n\n10.0.0.3\n\n")));
    TEST_ASSERT_EQUAL_STRING("password1", t.dialog.result().password);
    TEST_ASSERT_EQUAL_STRING("10.0.0.3", t.dialog.result().host);
    TEST_ASSERT_EQUAL_STRING(kToken, t.dialog.result().token);

    // The old password doesn't belong to another network
    t.type("setup\nother\n\n\n\n");
    TEST_ASSERT_EQUAL_STRING("other", t.dialog.result().ssid);
    TEST_ASSERT_EQUAL_STRING("", t.dialog.result().password);
}

void test_wrong_answers_are_asked_again()
{
    Terminal t;
    t.type("setup\r\r" + std::string(33, 'x') + "\rhome\rshort\rlongenough\r\rhttps://x\r10.0.0.2\rtiny\r");
    TEST_ASSERT_EQUAL(static_cast<int>(Action::Save), static_cast<int>(t.type(std::string(kToken) + "\r")));
    TEST_ASSERT_EQUAL_STRING("home", t.dialog.result().ssid);
    TEST_ASSERT_EQUAL_STRING("longenough", t.dialog.result().password);
    TEST_ASSERT_EQUAL_STRING("10.0.0.2", t.dialog.result().host);
}

void test_commands_and_editing()
{
    Terminal t;
    TEST_ASSERT_EQUAL(static_cast<int>(Action::Status), static_cast<int>(t.type("statux\bs\r\n")));
    TEST_ASSERT_EQUAL(static_cast<int>(Action::Forget), static_cast<int>(t.type(" forget \r\n")));
    TEST_ASSERT_EQUAL(static_cast<int>(Action::None), static_cast<int>(t.type("\b\b" + std::string(500, 'x') + "\r\n")));
    TEST_ASSERT_TRUE(t.showed("Commands:"));
}

void test_plain_text()
{
    TEST_ASSERT_EQUAL_STRING("It's a \"cafe\"...", plain("It’s a “café”…").c_str());
    TEST_ASSERT_EQUAL_STRING("bold, 2*3", plain("**bold**, 2*3").c_str());
    TEST_ASSERT_EQUAL_STRING("one two", plain("  one \n\n two 😀 ").c_str());
    TEST_ASSERT_EQUAL_STRING("", plain("مرحبا").c_str());
    TEST_ASSERT_EQUAL_STRING("abc", plain("abcdef", 4).c_str());
    TEST_ASSERT_EQUAL_STRING("ab", plain("ab\xE2").c_str());  // Cut in the middle of a character
}

void test_error_texts_fit_a_toast()
{
    for (int i = 0; i <= static_cast<int>(AssistantError::Other); ++i) {
        const char* text = assistantErrorText(static_cast<AssistantError>(i));
        TEST_ASSERT_LESS_OR_EQUAL(26, strlen(text));
    }
}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(test_server_addresses);
    RUN_TEST(test_first_setup);
    RUN_TEST(test_enter_keeps_saved_values);
    RUN_TEST(test_wrong_answers_are_asked_again);
    RUN_TEST(test_commands_and_editing);
    RUN_TEST(test_plain_text);
    RUN_TEST(test_error_texts_fit_a_toast);
    return UNITY_END();
}
