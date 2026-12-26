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

#include "api_internal.h"
#include "string.h"

const ApiRoute API_ROUTES [] = {
	{ "GET" , "/" , "service name and version (a web browser gets an introduction page)" } ,
	{ "GET" , "/v1/health" , "liveness check" } ,
	{ "GET" , "/v1/info" , "capabilities: levels, formats, limits, endpoints, table status" } ,
	{ "GET" , "/v1/status" , "load: jobs, uptime, table build progress" } ,
	{ "POST" , "/v1/validate" , "check a cube (parameter: cube)" } ,
	{ "POST" , "/v1/apply" , "apply moves to a cube (cube, scramble, moves, include_states)" } ,
	{ "GET" , "/v1/random" , "random scramble (moves=N) or random state, optional seed" } ,
	{ "POST" , "/v1/solve" , "solve and wait (cube|scramble, level, time_limit_ms, limit, include_states)" } ,
	{ "POST" , "/v1/jobs" , "start a solve in the background, answer 202 with an id" } ,
	{ "GET" , "/v1/jobs" , "list recent jobs" } ,
	{ "GET" , "/v1/jobs/{id}" , "job state and solution (wait_ms = long poll)" } ,
	{ "POST" , "/v1/jobs/{id}/next" , "hand out the next count moves (include_states)" } ,
	{ "POST" , "/v1/jobs/{id}/seek" , "move the cursor to position (0 = rewind)" } ,
	{ "POST" , "/v1/jobs/{id}/cancel" , "stop a running job, keeping the best solution so far" } ,
	{ "DELETE" , "/v1/jobs/{id}" , "cancel and forget a job" } ,
};
const size_t API_ROUTE_COUNT = sizeof (API_ROUTES) / sizeof (API_ROUTES [0]);

static int split_path (const char * path , char seg [5] [64])
{
	int n = 0;
	const char * p = path;
	while (*p != '\0')
	{
		while (*p == '/') p++;
		if (*p == '\0') break;
		if (n == 5) return 6;
		size_t len = strcspn (p , "/");
		if (len >= 64) return 6;
		memcpy (seg [n] , p , len);
		seg [n] [len] = '\0';
		n++;
		p += len;
	}
	return n;
}

static bool path_exists (int n , char seg [5] [64])
{
	if (n == 0) return true;
	if (n < 2 || strcmp (seg [0] , "v1") != 0) return false;
	const char * a = seg [1];
	if (n == 2) return !strcmp (a , "health") || !strcmp (a , "info") || !strcmp (a , "status") || !strcmp (a , "validate") ||
		!strcmp (a , "apply") || !strcmp (a , "random") || !strcmp (a , "solve") || !strcmp (a , "jobs");
	if (strcmp (a , "jobs") != 0) return false;
	if (n == 3) return true;
	if (n == 4) return !strcmp (seg [3] , "next") || !strcmp (seg [3] , "seek") || !strcmp (seg [3] , "cancel");
	return false;
}

void api_handle (const HttpRequest * req , HttpResponse * res , void * vctx)
{
	ApiContext * ctx = vctx;
	if (req -> method == HTTP_OPTIONS)
	{
		http_response_set_static (res , 204 , "text/plain" , "");
		return;
	}
	char seg [5] [64];
	int n = split_path (req -> path , seg);
	if (n > 5 || !path_exists (n , seg))
	{
		api_error_fmt (res , 404 , "not_found" , "no such endpoint: %s (see GET /v1/info)" , req -> path);
		return;
	}
	Params p;
	char err [200];
	if (!params_from_request (&p , req , err , sizeof err))
	{
		api_error (res , 400 , "invalid_json" , err);
		return;
	}
	HttpMethod m = req -> method == HTTP_HEAD ? HTTP_GET : req -> method;
	const bool GET = m == HTTP_GET , POST = m == HTTP_POST , DEL = m == HTTP_DELETE;
#define ALLOW(cond) do { if (!(cond)) { api_error(res, 405, "method_not_allowed", "this method is not allowed for this endpoint"); return; } } while (0)
	if (n == 0)
	{
		ALLOW (GET);
		if (req -> wants_html) api_home (res);
		else api_index (ctx , res);
		return;
	}
	const char * a = seg [1];
	if (n == 2)
	{
		if (!strcmp (a , "health"))
		{
			ALLOW (GET);
			api_health (ctx , res);
			return;
		}
		if (!strcmp (a , "info"))
		{
			ALLOW (GET);
			api_info (ctx , res);
			return;
		}
		if (!strcmp (a , "status"))
		{
			ALLOW (GET);
			api_status (ctx , res);
			return;
		}
		if (!strcmp (a , "validate"))
		{
			ALLOW (GET || POST);
			api_validate (ctx , &p , res);
			return;
		}
		if (!strcmp (a , "apply"))
		{
			ALLOW (GET || POST);
			api_apply (ctx , &p , res);
			return;
		}
		if (!strcmp (a , "random"))
		{
			ALLOW (GET || POST);
			api_random (ctx , &p , res);
			return;
		}
		if (!strcmp (a , "solve"))
		{
			ALLOW (GET || POST);
			api_solve (ctx , &p , res);
			return;
		}
		if (!strcmp (a , "jobs"))
		{
			ALLOW (GET || POST);
			if (POST) api_job_create (ctx , &p , res);
			else api_job_list (ctx , &p , res);
			return;
		}
	}
	const char * id = seg [2];
	if (n == 3)
	{
		ALLOW (GET || DEL);
		if (GET) api_job_get (ctx , id , &p , res);
		else api_job_delete (ctx , id , res);
		return;
	}
	if (n == 4)
	{
		ALLOW (POST);
		if (!strcmp (seg [3] , "next"))
		{
			api_job_next (ctx , id , &p , res);
			return;
		}
		if (!strcmp (seg [3] , "seek"))
		{
			api_job_seek (ctx , id , &p , res);
			return;
		}
		if (!strcmp (seg [3] , "cancel"))
		{
			api_job_cancel (ctx , id , res);
			return;
		}
	}
	api_error (res , 404 , "not_found" , "no such endpoint");
#undef ALLOW
}
