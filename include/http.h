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

#ifndef RUBIKS_HTTP_H
#define RUBIKS_HTTP_H

#include "common.h"
#include "strbuf.h"

#define HTTP_MAX_REQUEST   20480
#define HTTP_MAX_BODY      8192
#define HTTP_MAX_QUERY     2048
#define HTTP_IO_TIMEOUT_S  5

typedef enum
{
	HTTP_GET ,
	HTTP_HEAD ,
	HTTP_POST ,
	HTTP_DELETE ,
	HTTP_OPTIONS ,
	HTTP_OTHER
} HttpMethod;

typedef struct
{
	HttpMethod method;
	char path [512];
	char query [HTTP_MAX_QUERY];
	char body [HTTP_MAX_BODY + 1];
	size_t body_len;
	bool wants_html;
} HttpRequest;

typedef struct
{
	int status;
	const char * content_type;
	const char * body;
	size_t body_len;
	StrBuf buf;
} HttpResponse;

typedef struct
{
	bool ok;
	int error_status;
} HttpReadResult;

HttpReadResult http_read_request (int fd , HttpRequest * req);

void http_response_init (HttpResponse * res);
void http_response_free (HttpResponse * res);

void http_response_set_static (HttpResponse * res , int status ,
const char * content_type , const char * data);

void http_response_use_buf (HttpResponse * res , int status , const char * content_type);

bool http_send_response (int fd , const HttpResponse * res , bool head_only);

void http_set_logging (bool on);
bool http_logging_enabled (void);

const char * http_reason (int status);

#endif
