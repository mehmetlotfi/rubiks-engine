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

#ifndef RUBIKS_HTTP_SERVER_H
#define RUBIKS_HTTP_SERVER_H

#include "common.h"
#include "endpoint.h"
#include "http.h"
#include "threadpool.h"
#include "stdio.h"

typedef void (*HttpHandler)(const HttpRequest * req , HttpResponse * res , void * ctx);

typedef struct HttpServer HttpServer;

HttpServer * http_server_create (const Endpoint * ep , ThreadPool * pool ,
HttpHandler handler , void * ctx ,
char * err , size_t err_size);

void http_server_print_urls (const HttpServer * s , FILE * out);

Result http_server_run (HttpServer * s);

void http_server_stop (HttpServer * s);

void http_server_destroy (HttpServer * s);

#endif
