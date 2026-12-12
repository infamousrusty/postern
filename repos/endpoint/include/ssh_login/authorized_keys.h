/*
 * SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (C) 2026 RUSTY
 */

/*
 * Reading of the list of authorised public keys and checking of the user
 * name an SSH client sends. Pure logic without Genode, libc or libssh
 * dependencies, so that it can be built and tested on a host.
 *
 * The list has the layout of an OpenSSH 'authorized_keys' file with one
 * restriction: a line holds the key type, the key in Base64 and an optional
 * comment, nothing else. Lines with options in front of the key type (such
 * as 'no-touch-required') are invalid, and one invalid line makes the whole
 * list invalid. Empty lines and lines that start with '#' are skipped.
 *
 * Text is passed as references to arrays of fixed size, so every index is
 * checked against a size the compiler knows.
 */

#ifndef _SSH_LOGIN__AUTHORIZED_KEYS_H_
#define _SSH_LOGIN__AUTHORIZED_KEYS_H_

#include <stddef.h>

namespace Ssh_login {

	enum { KEY_TYPE_MAX = 47, KEY_BLOB_MAX = 1023, USER_MAX = 32 };

	using Key_type = char[KEY_TYPE_MAX + 1];
	using Key_blob = char[KEY_BLOB_MAX + 1];

	/* room for the longest valid name, one byte more and the terminator */
	using User = char[USER_MAX + 2];

	struct Key_line
	{
		Key_type type {};
		Key_blob blob {};
	};

	enum class Line { KEY, END, INVALID };

	static inline bool lower_or_digit(char const c)
	{
		return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
	}

	static inline bool key_type_char(char const c)
	{
		return lower_or_digit(c) || c == '-' || c == '@' || c == '.';
	}

	static inline bool base64_char(char const c)
	{
		return lower_or_digit(c) || (c >= 'A' && c <= 'Z') || c == '+' || c == '/' || c == '=';
	}

	static inline bool line_end(char const c)
	{
		return c == '\n' || c == 0;
	}

	/* byte of 'text' at 'pos', or 0 beyond the end */
	template<size_t N> char char_at(char const (&text)[N], size_t const pos)
	{
		return pos < N ? text[pos] : 0;
	}

	/* advance 'pos' to the end of the current line */
	template<size_t N> void skip_line(char const (&text)[N], size_t &pos)
	{
		for (size_t i = 0; i < N && !line_end(char_at(text, pos)); i++)
			pos++;
	}

	/*
	 * Copy the run of characters accepted by 'accept_fn' from 'text' at
	 * 'pos' into 'out', null-terminated. False if the run is empty or does
	 * not fit.
	 */
	template<size_t N, size_t M, typename FN>
	bool take_word(char const (&text)[N], size_t &pos, char (&out)[M], FN const &accept_fn)
	{
		size_t len = 0;

		for (; len < M - 1 && accept_fn(char_at(text, pos)); len++)
			out[len] = char_at(text, pos++);

		out[len] = 0;
		return len > 0 && !accept_fn(char_at(text, pos));
	}

	/* parse the line at 'pos', which is known to hold a key */
	template<size_t N> bool take_key(char const (&text)[N], size_t &pos, Key_line &key)
	{
		if (!take_word(text, pos, key.type, key_type_char) || char_at(text, pos) != ' ')
			return false;
		pos++;

		if (!take_word(text, pos, key.blob, base64_char))
			return false;

		/* the rest of the line is either nothing or a comment after a space */
		char const next = char_at(text, pos);
		if (!line_end(next) && next != ' ')
			return false;

		skip_line(text, pos);
		return true;
	}

	/*
	 * Read the next key from 'text', starting at 'pos' and leaving 'pos'
	 * behind that key's line. The text ends at the first null byte or at
	 * the end of the array.
	 */
	template<size_t N> Line next_key(char const (&text)[N], size_t &pos, Key_line &key)
	{
		/* at most one iteration per byte: each one consumes a line */
		for (size_t i = 0; i < N && pos < N; i++) {
			char const first = char_at(text, pos);

			if (first == 0)
				return Line::END;

			if (first == '\n') {
				pos++;
				continue;
			}
			if (first == '#') {
				skip_line(text, pos);
				continue;
			}
			return take_key(text, pos, key) ? Line::KEY : Line::INVALID;
		}
		return Line::END;
	}

	/*
	 * A user name is 1 to USER_MAX characters of [a-z0-9_-] and starts with
	 * a letter or digit. Everything else is refused before it reaches a log
	 * line or a lookup.
	 */
	static inline bool user_name_ok(User const &name)
	{
		if (!lower_or_digit(name[0]))
			return false;

		size_t len = 1;
		for (; len <= USER_MAX && name[len] != 0; len++)
			if (!lower_or_digit(name[len]) && name[len] != '-' && name[len] != '_')
				return false;

		return len <= USER_MAX;
	}
}

#endif /* _SSH_LOGIN__AUTHORIZED_KEYS_H_ */
