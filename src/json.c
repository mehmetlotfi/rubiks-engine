/*
 *  rubiks-engine - A standalone Rubik’s Cube solving engine that provides a simple API for external applications to solve 3×3×3 cubes.
 *
 *  Copyright (C) 2026  Mehmet Lotfi
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 3 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include "json.h"
#include "ctype.h"
#include "math.h"
#include "stdio.h"
#include "stdlib.h"
#include "string.h"

void json_writer_init (JsonWriter * w , StrBuf * sb)
{
	w -> sb = sb;
	w -> depth = 0;
	w -> first [0] = true;
	w -> after_key = false;
}

static void before_item (JsonWriter * w)
{
	if (w -> after_key)
	{
		w -> after_key = false;
		return;
	}
	if (!w -> first [w -> depth]) strbuf_putc (w -> sb , ',');
	w -> first [w -> depth] = false;
}

static void open_container (JsonWriter * w , char c)
{
	before_item (w);
	strbuf_putc (w -> sb , c);
	if (w -> depth < JSON_MAX_DEPTH) w -> depth++;
	w -> first [w -> depth] = true;
}

static void close_container (JsonWriter * w , char c)
{
	if (w -> depth > 0) w -> depth--;
	strbuf_putc (w -> sb , c);
}

void json_begin_object (JsonWriter * w)
{
	open_container (w , '{');
}
void json_end_object (JsonWriter * w)
{
	close_container (w , '}');
}
void json_begin_array (JsonWriter * w)
{
	open_container (w , '[');
}
void json_end_array (JsonWriter * w)
{
	close_container (w , ']');
}

static void write_escaped (StrBuf * sb , const char * s)
{
	strbuf_putc (sb , '"');
	for (const unsigned char * p = (const unsigned char *) s; *p; p++)
	{
		switch (*p)
		{
			case '"': strbuf_puts (sb , "\\\"");
				break;
			case '\\': strbuf_puts (sb , "\\\\");
				break;
			case '\n': strbuf_puts (sb , "\\n");
				break;
			case '\r': strbuf_puts (sb , "\\r");
				break;
			case '\t': strbuf_puts (sb , "\\t");
				break;
			default:
				if (*p < 0x20) strbuf_printf (sb , "\\u%04x" , *p);
				else strbuf_putc (sb , (char)*p);
		}
	}
	strbuf_putc (sb , '"');
}

void json_key (JsonWriter * w , const char * key)
{
	before_item (w);
	write_escaped (w -> sb , key);
	strbuf_putc (w -> sb , ':');
	w -> after_key = true;
}

void json_string (JsonWriter * w , const char * s)
{
	before_item (w);
	write_escaped (w -> sb , s);
}
void json_int (JsonWriter * w , long long v)
{
	before_item (w);
	strbuf_printf (w -> sb , "%lld" , v);
}
void json_bool (JsonWriter * w , bool v)
{
	before_item (w);
	strbuf_puts (w -> sb , v ? "true" : "false");
}
void json_null (JsonWriter * w)
{
	before_item (w);
	strbuf_puts (w -> sb , "null");
}

void json_number (JsonWriter * w , double v)
{
	before_item (w);
	if (!isfinite (v))
	{
		strbuf_puts (w -> sb , "null");
		return;
	}
	strbuf_printf (w -> sb , "%.3f" , v);
}

#define PARSE_MAX_DEPTH 12
#define PARSE_MAX_ITEMS 256

typedef struct
{
	const char * p;
	char * err;
	size_t err_size;
	bool failed;
} Parser;

static void fail (Parser * ps , const char * msg)
{
	if (!ps -> failed && ps -> err != NULL && ps -> err_size > 0) snprintf (ps -> err , ps -> err_size , "%s" , msg);
	ps -> failed = true;
}

static void skip_ws (Parser * ps)
{
	while (*ps -> p == ' ' || *ps -> p == '\t' || *ps -> p == '\n' || *ps -> p == '\r') ps -> p++;
}

static int hex4 (const char * s)
{
	int v = 0;
	for (int i = 0; i < 4; i++)
	{
		if (!isxdigit ((unsigned char) s [i])) return -1;
		v = v * 16 + (isdigit ((unsigned char) s [i]) ? s [i] - '0' : (tolower ((unsigned char) s [i]) - 'a' + 10));
	}
	return v;
}

static void put_utf8 (StrBuf * sb , int cp)
{
	if (cp < 0x80) strbuf_putc (sb , (char) cp);
	else if (cp < 0x800)
	{
		strbuf_putc (sb , (char)(0xC0 | (cp >> 6)));
		strbuf_putc (sb , (char)(0x80 | (cp & 0x3F)));
	}
	else
	{
		strbuf_putc (sb , (char)(0xE0 | (cp >> 12)));
		strbuf_putc (sb , (char)(0x80 | ((cp >> 6) & 0x3F)));
		strbuf_putc (sb , (char)(0x80 | (cp & 0x3F)));
	}
}

static char * parse_string_raw (Parser * ps)
{
	StrBuf sb;
	strbuf_init (&sb);
	ps -> p++;
	while (*ps -> p != '"')
	{
		unsigned char c = (unsigned char)*ps -> p;
		if (c == '\0' || c < 0x20)
		{
			fail (ps , "unterminated string");
			strbuf_free (&sb);
			return NULL;
		}
		if (c == '\\')
		{
			ps -> p++;
			switch (*ps -> p)
			{
				case '"': strbuf_putc (&sb , '"');
					break;
				case '\\': strbuf_putc (&sb , '\\');
					break;
				case '/': strbuf_putc (&sb , '/');
					break;
				case 'n': strbuf_putc (&sb , '\n');
					break;
				case 'r': strbuf_putc (&sb , '\r');
					break;
				case 't': strbuf_putc (&sb , '\t');
					break;
				case 'b': strbuf_putc (&sb , '\b');
					break;
				case 'f': strbuf_putc (&sb , '\f');
					break;
				case 'u':
					{
						int cp = hex4 (ps -> p + 1);
						if (cp < 0)
						{
							fail (ps , "bad \\u escape");
							strbuf_free (&sb);
							return NULL;
						}
						put_utf8 (&sb , cp);
						ps -> p += 4;
						break;
					}
				default: fail (ps , "bad escape");
					strbuf_free (&sb);
					return NULL;
			}
			ps -> p++;
		}
		else
		{
			strbuf_putc (&sb , (char) c);
			ps -> p++;
		}
	}
	ps -> p++;
	if (sb.failed)
	{
		strbuf_free (&sb);
		fail (ps , "out of memory");
		return NULL;
	}
	return sb.data;
}

static bool parse_value (Parser * ps , JsonValue * out , int depth);

static bool parse_container (Parser * ps , JsonValue * out , int depth , bool is_object)
{
	char close = is_object ? '}' : ']';
	out -> type = is_object ? J_OBJECT : J_ARRAY;
	ps -> p++;
	size_t cap = 0;
	skip_ws (ps);
	if (*ps -> p == close)
	{
		ps -> p++;
		return true;
	}
	for (;;)
	{
		if (out -> count >= PARSE_MAX_ITEMS)
		{
			fail (ps , "too many items");
			return false;
		}
		if (out -> count == cap)
		{
			cap = cap ? cap * 2 : 8;
			JsonValue * ni = realloc (out -> items , cap * sizeof (JsonValue));
			if (ni == NULL)
			{
				fail (ps , "out of memory");
				return false;
			}
			out -> items = ni;
			if (is_object)
			{
				char ** nk = realloc (out -> keys , cap * sizeof (char *));
				if (nk == NULL)
				{
					fail (ps , "out of memory");
					return false;
				}
				out -> keys = nk;
			}
		}
		skip_ws (ps);
		if (is_object)
		{
			if (*ps -> p != '"')
			{
				fail (ps , "object key must be a string");
				return false;
			}
			char * k = parse_string_raw (ps);
			if (k == NULL) return false;
			skip_ws (ps);
			if (*ps -> p != ':')
			{
				free (k);
				fail (ps , "expected ':' after key");
				return false;
			}
			ps -> p++;
			out -> keys [out -> count] = k;
		}
		JsonValue * slot = &out -> items [out -> count];
		memset (slot , 0 , sizeof (*slot));
		out -> count++;
		if (!parse_value (ps , slot , depth + 1)) return false;
		skip_ws (ps);
		if (*ps -> p == ',')
		{
			ps -> p++;
			continue;
		}
		if (*ps -> p == close)
		{
			ps -> p++;
			return true;
		}
		fail (ps , is_object ? "expected ',' or '}'" : "expected ',' or ']'");
		return false;
	}
}

static bool parse_value (Parser * ps , JsonValue * out , int depth)
{
	if (depth > PARSE_MAX_DEPTH)
	{
		fail (ps , "nesting too deep");
		return false;
	}
	skip_ws (ps);
	char c = *ps -> p;
	if (c == '{') return parse_container (ps , out , depth , true);
	if (c == '[') return parse_container (ps , out , depth , false);
	if (c == '"')
	{
		out -> type = J_STRING;
		out -> string = parse_string_raw (ps);
		return out -> string != NULL;
	}
	if (strncmp (ps -> p , "true" , 4) == 0)
	{
		out -> type = J_BOOL;
		out -> boolean = true;
		ps -> p += 4;
		return true;
	}
	if (strncmp (ps -> p , "false" , 5) == 0)
	{
		out -> type = J_BOOL;
		out -> boolean = false;
		ps -> p += 5;
		return true;
	}
	if (strncmp (ps -> p , "null" , 4) == 0)
	{
		out -> type = J_NULL;
		ps -> p += 4;
		return true;
	}
	if (c == '-' || isdigit ((unsigned char) c))
	{
		char * end = NULL;
		out -> type = J_NUMBER;
		out -> number = strtod (ps -> p , &end);
		if (end == ps -> p)
		{
			fail (ps , "bad number");
			return false;
		}
		ps -> p = end;
		return true;
	}
	fail (ps , "unexpected character in JSON");
	return false;
}

static void free_contents (JsonValue * v)
{
	free (v -> string);
	for (size_t i = 0; i < v -> count; i++)
	{
		free_contents (&v -> items [i]);
		if (v -> keys != NULL) free (v -> keys [i]);
	}
	free (v -> items);
	free (v -> keys);
}

void json_free (JsonValue * v)
{
	if (v == NULL) return;
	free_contents (v);
	free (v);
}

JsonValue * json_parse (const char * text , char * err , size_t err_size)
{
	Parser ps = { text , err , err_size , false };
	JsonValue * root = calloc (1 , sizeof (*root));
	if (root == NULL)
	{
		fail (&ps , "out of memory");
		return NULL;
	}
	bool ok = parse_value (&ps , root , 0);
	if (ok)
	{
		skip_ws (&ps);
		if (*ps.p != '\0')
		{
			fail (&ps , "extra text after the JSON value");
			ok = false;
		}
	}
	if (!ok)
	{
		json_free (root);
		return NULL;
	}
	return root;
}

const JsonValue * json_get (const JsonValue * obj , const char * key)
{
	if (obj == NULL || obj -> type != J_OBJECT) return NULL;
	for (size_t i = 0; i < obj -> count; i++)
		if (strcmp (obj -> keys [i] , key) == 0) return &obj -> items [i];
	return NULL;
}
