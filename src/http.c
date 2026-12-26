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

#include "http.h"
#include "ctype.h"
#include "errno.h"
#include "stdio.h"
#include "stdlib.h"
#include "string.h"
#include "strings.h"
#include "sys/socket.h"
#include "sys/time.h"
#include "sys/types.h"

static void set_timeouts (int fd)
{
	struct timeval tv = { HTTP_IO_TIMEOUT_S , 0 };
	setsockopt (fd , SOL_SOCKET , SO_RCVTIMEO , &tv , sizeof (tv));
	setsockopt (fd , SOL_SOCKET , SO_SNDTIMEO , &tv , sizeof (tv));
}

static HttpMethod parse_method (const char * m , size_t n)
{
	if (n == 3 && memcmp (m , "GET" , 3) == 0) return HTTP_GET;
	if (n == 4 && memcmp (m , "HEAD" , 4) == 0) return HTTP_HEAD;
	if (n == 4 && memcmp (m , "POST" , 4) == 0) return HTTP_POST;
	if (n == 6 && memcmp (m , "DELETE" , 6) == 0) return HTTP_DELETE;
	if (n == 7 && memcmp (m , "OPTIONS" , 7) == 0) return HTTP_OPTIONS;
	return HTTP_OTHER;
}

static const char * find_header (const char * hdrs , size_t len , const char * name)
{
	size_t nl = strlen (name);
	const char * end = hdrs + len;
	for (const char * line = hdrs; line < end;)
	{
		const char * eol = memchr (line , '\n' , (size_t)(end - line));
		if (eol == NULL) eol = end;
		if ((size_t)(eol - line) > nl + 1 && strncasecmp (line , name , nl) == 0 && line [nl] == ':')
		{
			const char * v = line + nl + 1;
			while (v < eol && (*v == ' ' || *v == '\t')) v++;
			return v;
		}
		line = eol + 1;
	}
	return NULL;
}

static bool parse_request_line (const char * buf , size_t len , HttpRequest * req)
{
	const char * eol = memchr (buf , '\r' , len);
	if (eol == NULL) eol = memchr (buf , '\n' , len);
	if (eol == NULL) return false;
	const char * sp1 = memchr (buf , ' ' , (size_t)(eol - buf));
	if (sp1 == NULL) return false;
	const char * target = sp1 + 1;
	const char * sp2 = memchr (target , ' ' , (size_t)(eol - target));
	if (sp2 == NULL || sp2 == target) return false;
	req -> method = parse_method (buf , (size_t)(sp1 - buf));
	size_t plen = (size_t)(sp2 - target);
	const char * q = memchr (target , '?' , plen);
	if (q != NULL)
	{
		size_t qlen = plen - (size_t)(q - target) - 1;
		if (qlen >= sizeof (req -> query)) return false;
		memcpy (req -> query , q + 1 , qlen);
		req -> query [qlen] = '\0';
		plen = (size_t)(q - target);
	}
	if (plen == 0 || plen >= sizeof (req -> path) || target [0] != '/') return false;
	memcpy (req -> path , target , plen);
	req -> path [plen] = '\0';
	return true;
}

HttpReadResult http_read_request (int fd , HttpRequest * req)
{
	HttpReadResult bad = { false , 400 };
	static const char END_OF_HEADERS [] = "\r\n\r\n";
	char buf [HTTP_MAX_REQUEST + 1];
	size_t used = 0;
	const char * hdr_end = NULL;
	memset (req , 0 , sizeof (*req));
	set_timeouts (fd);
	while (hdr_end == NULL)
	{
		if (used >= HTTP_MAX_REQUEST)
		{
			bad.error_status = 431;
			return bad;
		}
		ssize_t n = recv (fd , buf + used , HTTP_MAX_REQUEST - used , 0);
		if (n < 0 && errno == EINTR) continue;
		if (n <= 0)
		{
			bad.error_status = 408;
			return bad;
		}
		used += (size_t) n;
		buf [used] = '\0';
		hdr_end = strstr (buf , END_OF_HEADERS);
	}
	size_t head_len = (size_t)(hdr_end - buf) + 4;
	if (!parse_request_line (buf , head_len , req)) return bad;
	const char * accept = find_header (buf , head_len , "Accept");
	if (accept != NULL)
	{
		const char * hit = strstr (accept , "text/html");
		req -> wants_html = hit != NULL && hit < accept + strcspn (accept , "\r\n");
	}
	size_t want = 0;
	const char * cl = find_header (buf , head_len , "Content-Length");
	if (cl != NULL)
	{
		char * endp = NULL;
		long v = strtol (cl , &endp , 10);
		if (endp == cl || v < 0) return bad;
		if (v > HTTP_MAX_BODY)
		{
			bad.error_status = 413;
			return bad;
		}
		want = (size_t) v;
	}
	if (head_len + want > HTTP_MAX_REQUEST)
	{
		bad.error_status = 413;
		return bad;
	}
	while (used < head_len + want)
	{
		ssize_t n = recv (fd , buf + used , head_len + want - used , 0);
		if (n < 0 && errno == EINTR) continue;
		if (n <= 0)
		{
			bad.error_status = 408;
			return bad;
		}
		used += (size_t) n;
	}
	memcpy (req -> body , buf + head_len , want);
	req -> body [want] = '\0';
	req -> body_len = want;
	HttpReadResult ok = { true , 0 };
	return ok;
}

static bool logging_on = true;
void http_set_logging (bool on)
{
	logging_on = on;
}
bool http_logging_enabled (void)
{
	return logging_on;
}

const char * http_reason (int status)
{
	switch (status)
	{
		case 200: return "OK";
		case 201: return "Created";
		case 202: return "Accepted";
		case 204: return "No Content";
		case 400: return "Bad Request";
		case 404: return "Not Found";
		case 405: return "Method Not Allowed";
		case 408: return "Request Timeout";
		case 409: return "Conflict";
		case 410: return "Gone";
		case 413: return "Payload Too Large";
		case 422: return "Unprocessable Entity";
		case 431: return "Request Header Fields Too Large";
		case 500: return "Internal Server Error";
		case 503: return "Service Unavailable";
		default: return "Unknown";
	}
}

void http_response_init (HttpResponse * res)
{
	memset (res , 0 , sizeof (*res));
	res -> status = 200;
	res -> content_type = "text/plain; charset=utf-8";
	res -> body = "";
	strbuf_init (&res -> buf);
}

void http_response_free (HttpResponse * res)
{
	strbuf_free (&res -> buf);
}

void http_response_set_static (HttpResponse * res , int status ,
const char * content_type , const char * data)
{
	res -> status = status;
	res -> content_type = content_type;
	res -> body = data;
	res -> body_len = strlen (data);
}

void http_response_use_buf (HttpResponse * res , int status , const char * content_type)
{
	res -> status = status;
	res -> content_type = content_type;
	res -> body = res -> buf.data;
	res -> body_len = res -> buf.len;
}

static bool send_all (int fd , const char * data , size_t len)
{
	while (len > 0)
	{
		ssize_t n = send (fd , data , len , 0);
		if (n < 0 && errno == EINTR) continue;
		if (n <= 0) return false;
		data += n;
		len -= (size_t) n;
	}
	return true;
}

bool http_send_response (int fd , const HttpResponse * res , bool head_only)
{
	char head [640];
	int n = snprintf (head , sizeof (head) ,
	"HTTP/1.1 %d %s\r\n"
	"Content-Type: %s\r\n"
	"Content-Length: %zu\r\n"
	"Connection: close\r\n"
	"Cache-Control: no-store\r\n"
	"X-Content-Type-Options: nosniff\r\n"
	"Access-Control-Allow-Origin: *\r\n"
	"Access-Control-Allow-Methods: GET, POST, DELETE, OPTIONS\r\n"
	"Access-Control-Allow-Headers: Content-Type\r\n"
	"\r\n" ,
	res -> status , http_reason (res -> status) , res -> content_type , res -> body_len);
	if (n < 0 || (size_t) n >= sizeof (head)) return false;
	if (!send_all (fd , head , (size_t) n)) return false;
	if (head_only || res -> status == 204) return true;
	return send_all (fd , res -> body , res -> body_len);
}
