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

#include "http_server.h"
#include "arpa/inet.h"
#include "errno.h"
#include "fcntl.h"
#include "ifaddrs.h"
#include "netdb.h"
#include "netinet/in.h"
#include "poll.h"
#include "stdatomic.h"
#include "stdlib.h"
#include "string.h"
#include "sys/socket.h"
#include "sys/time.h"
#include "sys/types.h"
#include "time.h"
#include "unistd.h"

#define MAX_LISTENERS 8
#define LISTEN_BACKLOG 128

struct HttpServer
{
	Endpoint endpoint;
	int listeners [MAX_LISTENERS];
	int n_listeners;
	bool has_v4 , has_v6;
	int wake_pipe [2];
	atomic_bool stopping;
	ThreadPool * pool;
	HttpHandler handler;
	void * handler_ctx;
};

typedef struct
{
	HttpServer * server;
	int fd;
	struct sockaddr_storage peer;
	socklen_t peer_len;
} Connection;

static void set_nonblocking (int fd)
{
	int fl = fcntl (fd , F_GETFL , 0);
	if (fl >= 0) fcntl (fd , F_SETFL , fl | O_NONBLOCK);
}

static void set_cloexec (int fd)
{
	int fl = fcntl (fd , F_GETFD , 0);
	if (fl >= 0) fcntl (fd , F_SETFD , fl | FD_CLOEXEC);
}

static void addr_to_text (const struct sockaddr * sa , socklen_t len , char * out , size_t n)
{
	if (getnameinfo (sa , len , out , (socklen_t) n , NULL , 0 , NI_NUMERICHOST) != 0)
		snprintf (out , n , "?");
}

static int open_one (const struct addrinfo * ai , int * err_out)
{
	int fd = socket (ai -> ai_family , ai -> ai_socktype , ai -> ai_protocol);
	if (fd < 0)
	{
		*err_out = errno;
		return -1;
	}
	int on = 1;
	setsockopt (fd , SOL_SOCKET , SO_REUSEADDR , &on , sizeof (on));
#ifdef IPV6_V6ONLY
	if (ai -> ai_family == AF_INET6)
		setsockopt (fd , IPPROTO_IPV6 , IPV6_V6ONLY , &on , sizeof (on));
#endif
	if (bind (fd , ai -> ai_addr , ai -> ai_addrlen) < 0 || listen (fd , LISTEN_BACKLOG) < 0)
	{
		*err_out = errno;
		close (fd);
		return -1;
	}
	set_cloexec (fd);
	set_nonblocking (fd);
	return fd;
}

static bool open_listeners (HttpServer * s , char * err , size_t err_size)
{
	struct addrinfo hints , *list = NULL;
	memset (&hints , 0 , sizeof (hints));
	hints.ai_family = AF_UNSPEC;
	hints.ai_socktype = SOCK_STREAM;
	hints.ai_flags = AI_PASSIVE;
	const char * host = s -> endpoint.wildcard ? NULL : s -> endpoint.host;
	int rc = getaddrinfo (host , s -> endpoint.port , &hints , &list);
	if (rc != 0)
	{
		snprintf (err , err_size , "cannot resolve '%s': %s" ,
		host ? host : "(all interfaces)" , gai_strerror (rc));
		return false;
	}
	int last_errno = 0;
	for (const struct addrinfo * ai = list; ai != NULL && s -> n_listeners < MAX_LISTENERS;
	ai = ai -> ai_next)
	{
		int e = 0;
		int fd = open_one (ai , &e);
		if (fd < 0)
		{
			bool skippable = (e == EAFNOSUPPORT || e == EPROTONOSUPPORT ||
			e == EADDRNOTAVAIL) && s -> endpoint.wildcard;
			if (!skippable) last_errno = e;
			continue;
		}
		s -> listeners [s -> n_listeners++] = fd;
		if (ai -> ai_family == AF_INET) s -> has_v4 = true;
		if (ai -> ai_family == AF_INET6) s -> has_v6 = true;
	}
	freeaddrinfo (list);
	if (last_errno != 0 || s -> n_listeners == 0)
	{
		snprintf (err , err_size , "cannot listen on %s:%s: %s" ,
		host ? host : "*" , s -> endpoint.port ,
		strerror (last_errno ? last_errno : EADDRNOTAVAIL));
		for (int i = 0; i < s -> n_listeners; i++) close (s -> listeners [i]);
		s -> n_listeners = 0;
		return false;
	}
	return true;
}

HttpServer * http_server_create (const Endpoint * ep , ThreadPool * pool ,
HttpHandler handler , void * ctx ,
char * err , size_t err_size)
{
	HttpServer * s = calloc (1 , sizeof (*s));
	if (s == NULL)
	{
		snprintf (err , err_size , "out of memory");
		return NULL;
	}
	s -> endpoint = *ep;
	s -> pool = pool;
	s -> handler = handler;
	s -> handler_ctx = ctx;
	s -> wake_pipe [0] = s -> wake_pipe [1] = -1;
	atomic_init (&s -> stopping , false);
	if (pipe (s -> wake_pipe) < 0)
	{
		snprintf (err , err_size , "pipe: %s" , strerror (errno));
		free (s);
		return NULL;
	}
	for (int i = 0; i < 2; i++)
	{
		set_cloexec (s -> wake_pipe [i]);
		set_nonblocking (s -> wake_pipe [i]);
	}
	if (!open_listeners (s , err , err_size))
	{
		close (s -> wake_pipe [0]);
		close (s -> wake_pipe [1]);
		free (s);
		return NULL;
	}
	return s;
}

void http_server_print_urls (const HttpServer * s , FILE * out)
{
	if (!s -> endpoint.wildcard)
	{
		bool v6 = strchr (s -> endpoint.host , ':') != NULL;
		fprintf (out , "  http://%s%s%s:%s/\n" , v6 ? "[" : "" , s -> endpoint.host ,
		v6 ? "]" : "" , s -> endpoint.port);
		return;
	}
	struct ifaddrs * ifs = NULL;
	if (getifaddrs (&ifs) != 0)
	{
		fprintf (out , "  http://localhost:%s/\n" , s -> endpoint.port);
		return;
	}
	for (const struct ifaddrs * i = ifs; i != NULL; i = i -> ifa_next)
	{
		if (i -> ifa_addr == NULL) continue;
		char text [NI_MAXHOST];
		if (i -> ifa_addr -> sa_family == AF_INET && s -> has_v4)
		{
			addr_to_text (i -> ifa_addr , sizeof (struct sockaddr_in) , text , sizeof (text));
			fprintf (out , "  http://%s:%s/   (%s)\n" , text , s -> endpoint.port , i -> ifa_name);
		}
		else if (i -> ifa_addr -> sa_family == AF_INET6 && s -> has_v6)
		{
			const struct sockaddr_in6 * a6 = (const struct sockaddr_in6 *)(const void *) i -> ifa_addr;
			if (IN6_IS_ADDR_LINKLOCAL (&a6 -> sin6_addr)) continue;
			addr_to_text (i -> ifa_addr , sizeof (struct sockaddr_in6) , text , sizeof (text));
			fprintf (out , "  http://[%s]:%s/   (%s)\n" , text , s -> endpoint.port , i -> ifa_name);
		}
	}
	freeifaddrs (ifs);
}

static const char * method_name (HttpMethod m)
{
	switch (m)
	{
		case HTTP_GET: return "GET";
		case HTTP_HEAD: return "HEAD";
		case HTTP_POST: return "POST";
		case HTTP_DELETE: return "DELETE";
		case HTTP_OPTIONS: return "OPTIONS";
		default: return "?";
	}
}

static void log_request (const Connection * c , const char * method , const char * path , int status)
{
	if (!http_logging_enabled ()) return;
	char who [NI_MAXHOST] , when [16];
	time_t now = time (NULL);
	struct tm tm;
	localtime_r (&now , &tm);
	strftime (when , sizeof (when) , "%H:%M:%S" , &tm);
	addr_to_text ((const struct sockaddr *)&c -> peer , c -> peer_len , who , sizeof (who));
	printf ("[%s] %s %s %s -> %d\n" , when , who , method , path , status);
	fflush (stdout);
}

static void * connection_task (void * arg)
{
	Connection * c = (Connection *) arg;
	HttpServer * s = c -> server;
	HttpRequest * req = malloc (sizeof (*req));
	HttpResponse res;
	http_response_init (&res);
	if (req == NULL)
	{
		http_response_set_static (&res , 500 , "text/plain; charset=utf-8" , "out of memory\n");
		http_send_response (c -> fd , &res , false);
	}
	else
	{
		HttpReadResult rr = http_read_request (c -> fd , req);
		if (!rr.ok)
		{
			http_response_set_static (&res , rr.error_status , "text/plain; charset=utf-8" ,
			http_reason (rr.error_status));
			http_send_response (c -> fd , &res , false);
			log_request (c , "?" , "?" , res.status);
		}
		else
		{
			s -> handler (req , &res , s -> handler_ctx);
			http_send_response (c -> fd , &res , req -> method == HTTP_HEAD);
			log_request (c , method_name (req -> method) , req -> path , res.status);
		}
		free (req);
	}
	http_response_free (&res);
	shutdown (c -> fd , SHUT_RDWR);
	close (c -> fd);
	free (c);
	return NULL;
}

static void reject_busy (Connection * c)
{
	HttpResponse res;
	http_response_init (&res);
	http_response_set_static (&res , 503 , "text/plain; charset=utf-8" , "server busy, try again\n");
	struct timeval tv = { 1 , 0 };
	setsockopt (c -> fd , SOL_SOCKET , SO_SNDTIMEO , &tv , sizeof (tv));
	http_send_response (c -> fd , &res , false);
	log_request (c , "?" , "?" , 503);
	http_response_free (&res);
	close (c -> fd);
	free (c);
}

static void accept_ready (HttpServer * s , int lfd)
{
	for (;;)
	{
		Connection * c = calloc (1 , sizeof (*c));
		if (c == NULL) return;
		c -> server = s;
		c -> peer_len = sizeof (c -> peer);
		c -> fd = accept (lfd , (struct sockaddr *)&c -> peer , &c -> peer_len);
		if (c -> fd < 0)
		{
			int e = errno;
			free (c);
			if (e == EINTR || e == ECONNABORTED) continue;
			if (e == EMFILE || e == ENFILE)
			{
				struct timespec ts = { 0 , 50 * 1000 * 1000 };
				nanosleep (&ts , NULL);
			}
			return;
		}
		set_cloexec (c -> fd);
		int fl = fcntl (c -> fd , F_GETFL , 0);
		if (fl >= 0) fcntl (c -> fd , F_SETFL , fl & ~O_NONBLOCK);
		if (threadpool_submit (s -> pool , connection_task , c) != RS_OK) reject_busy (c);
	}
}

Result http_server_run (HttpServer * s)
{
	struct pollfd fds [MAX_LISTENERS + 1];
	int n = 0;
	for (int i = 0; i < s -> n_listeners; i++)
	{
		fds [n].fd = s -> listeners [i];
		fds [n].events = POLLIN;
		n++;
	}
	fds [n].fd = s -> wake_pipe [0];
	fds [n].events = POLLIN;
	n++;
	while (!atomic_load (&s -> stopping))
	{
		int rc = poll (fds , (nfds_t) n , -1);
		if (rc < 0)
		{
			if (errno == EINTR) continue;
			return RS_ERR_INTERNAL;
		}
		if (fds [n - 1].revents & POLLIN) break;
		for (int i = 0; i < n - 1; i++)
			if (fds [i].revents & POLLIN) accept_ready (s , fds [i].fd);
	}
	return RS_OK;
}

void http_server_stop (HttpServer * s)
{
	if (s == NULL) return;
	atomic_store (&s -> stopping , true);
	char b = 1;
	ssize_t r = write (s -> wake_pipe [1] , &b , 1);
	(void) r;
}

void http_server_destroy (HttpServer * s)
{
	if (s == NULL) return;
	for (int i = 0; i < s -> n_listeners; i++) close (s -> listeners [i]);
	close (s -> wake_pipe [0]);
	close (s -> wake_pipe [1]);
	free (s);
}
