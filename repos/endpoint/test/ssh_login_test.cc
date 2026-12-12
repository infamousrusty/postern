/*
 * SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (C) 2026 RUSTY
 */

/*
 * Host-side unit tests for the Genode-independent logic of the SSH login
 * test server: the authorised-keys reader and the user-name check. Built
 * and run by tool/host-test.sh with the address and undefined-behaviour
 * sanitisers.
 */

#include <ssh_login/authorized_keys.h>

#include <cstdio>
#include <cstring>

using namespace Ssh_login;

static int failures = 0;

static void check(bool const ok, char const *what)
{
	if (!ok) {
		std::printf("FAILED: %s\n", what);
		failures++;
	}
}

using Text = char[256];

/* number of keys in 'text', or -1 if the list is invalid */
static int count_keys(Text const &text)
{
	size_t pos = 0;
	Key_line key {};

	for (int count = 0; count < 100; count++) {
		Line const line = next_key(text, pos, key);
		if (line == Line::END)
			return count;
		if (line == Line::INVALID)
			return -1;
	}
	return -1;
}

static void test_valid_lists()
{
	Text const two { "# operators\n\nssh-ed25519 AAAAC3Nz+/= alice@example\n"
		             "sk-ssh-ed25519@openssh.com AAAAGnNr\n" };
	size_t pos = 0;
	Key_line key {};

	check(next_key(two, pos, key) == Line::KEY, "first key found");
	check(std::strcmp(key.type, "ssh-ed25519") == 0, "first key type");
	check(std::strcmp(key.blob, "AAAAC3Nz+/=") == 0, "first key blob");
	check(next_key(two, pos, key) == Line::KEY, "second key found");
	check(std::strcmp(key.type, "sk-ssh-ed25519@openssh.com") == 0, "second key type");
	check(std::strcmp(key.blob, "AAAAGnNr") == 0, "second key blob");
	check(next_key(two, pos, key) == Line::END, "end after the second key");
	check(next_key(two, pos, key) == Line::END, "end stays the end");

	Text const empty {};
	check(count_keys(empty) == 0, "empty list");

	Text const comments { "# one\n#two\n\n\n" };
	check(count_keys(comments) == 0, "comments and empty lines only");

	Text const no_newline { "ssh-ed25519 AAAA" };
	check(count_keys(no_newline) == 1, "last line without a newline");
}

static void test_invalid_lists()
{
	Text const option { "no-touch-required sk-ssh-ed25519@openssh.com AAAA\n" };
	check(count_keys(option) == -1, "option in front of the key type");

	Text const quoted { "command=\"x\" ssh-ed25519 AAAA\n" };
	check(count_keys(quoted) == -1, "quoted option");

	Text const no_blob { "ssh-ed25519\n" };
	check(count_keys(no_blob) == -1, "key type without a key");

	Text const empty_blob { "ssh-ed25519 \n" };
	check(count_keys(empty_blob) == -1, "key type and a space without a key");

	Text const bad_start { "ssh-ed25519 *AAA\n" };
	check(count_keys(bad_start) == -1, "key that starts outside Base64");

	Text const bad_blob { "ssh-ed25519 AAAA*AAA\n" };
	check(count_keys(bad_blob) == -1, "character outside Base64 in the key");

	Text const tab { "ssh-ed25519\tAAAA\n" };
	check(count_keys(tab) == -1, "tab as separator");

	Text const leading_space { " ssh-ed25519 AAAA\n" };
	check(count_keys(leading_space) == -1, "leading space");

	Text const cr { "ssh-ed25519 AAAA\r\n" };
	check(count_keys(cr) == -1, "carriage return");

	Text const second_bad { "ssh-ed25519 AAAA\nrubbish\n" };
	check(count_keys(second_bad) == -1, "valid line followed by an invalid one");

	/* a key type longer than the buffer */
	Text long_type {};
	std::memset(long_type, 'a', KEY_TYPE_MAX + 1);
	std::memcpy(&long_type[KEY_TYPE_MAX + 1], " AAAA\n", 6);
	check(count_keys(long_type) == -1, "key type too long");

	/* a text that fills the array without a terminator */
	char full[32];
	std::memset(full, 'a', sizeof(full));
	size_t pos = 0;
	Key_line key {};
	check(next_key(full, pos, key) == Line::INVALID, "unterminated text");
}

static void test_blob_limit()
{
	static char text[KEY_BLOB_MAX + 64] {};
	std::memcpy(text, "ssh-ed25519 ", 12);
	std::memset(&text[12], 'A', KEY_BLOB_MAX);

	size_t pos = 0;
	Key_line key {};
	check(next_key(text, pos, key) == Line::KEY, "key of the maximum length");
	check(std::strlen(key.blob) == KEY_BLOB_MAX, "maximum length kept");

	text[12 + KEY_BLOB_MAX] = 'A';
	pos = 0;
	check(next_key(text, pos, key) == Line::INVALID, "key one byte too long");
}

static bool user_ok(char const *name)
{
	User user {};
	std::strncpy(user, name, sizeof(user) - 1);
	return user_name_ok(user);
}

static void test_user_names()
{
	check(user_ok("console0"), "plain name");
	check(user_ok("a"), "one character");
	check(user_ok("0-serial_a"), "digits, dash and underscore");
	check(user_ok("abcdefghijklmnopqrstuvwxyz012345"), "32 characters");

	check(!user_ok(""), "empty name");
	check(!user_ok("abcdefghijklmnopqrstuvwxyz0123456"), "33 characters");
	check(!user_ok("-console"), "leading dash");
	check(!user_ok("Console"), "upper case");
	check(!user_ok("con sole"), "space");
	check(!user_ok("con\nsole"), "line break");
	check(!user_ok("con\x1b[31m"), "escape sequence");
	check(!user_ok("root;reboot"), "shell punctuation");
	check(!user_ok("../etc"), "path");
}

int main()
{
	test_valid_lists();
	test_invalid_lists();
	test_blob_limit();
	test_user_names();

	if (failures > 0) {
		std::printf("%d checks failed\n", failures);
		return 1;
	}
	std::printf("ssh_login host tests passed\n");
	return 0;
}
