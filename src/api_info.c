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
#include "version.h"
#include "facelet.h"
#include "moves.h"
#include "solve.h"
#include "unistd.h"

static const char * table_state_name (int s)
{
	switch (s)
	{
		case PDB_IDLE: return "not-started";
		case PDB_LOADING: return "loading";
		case PDB_BUILDING: return "building";
		case PDB_READY: return "ready";
		case PDB_FAILED: return "failed";
	}
	return "unknown";
}

static void write_tables (JsonWriter * w , const ApiContext * ctx)
{
	TableInfo ti;
	tablestore_info (ctx -> tables , &ti);
	json_begin_object (w);
	json_key (w , "state");
	json_string (w , table_state_name (ti.state));
	json_key (w , "ready");
	json_bool (w , ti.state == PDB_READY);
	json_key (w , "build_step");
	json_int (w , ti.step);
	json_key (w , "build_depth");
	json_int (w , ti.depth);
	json_key (w , "loaded_from_cache");
	json_bool (w , ti.from_cache);
	json_key (w , "directory");
	json_string (w , ti.dir);
	json_key (w , "needed_by_level");
	json_int (w , 4);
	json_end_object (w);
}

void api_index (const ApiContext * ctx , HttpResponse * res)
{
	(void) ctx;
	ApiJson j;
	api_begin (&j , res);
	JsonWriter * w = &j.w;
	json_begin_object (w);
	json_key (w , "name");
	json_string (w , PROGRAM_NAME);
	json_key (w , "version");
	json_string (w , PROGRAM_VERSION);
	json_key (w , "api");
	json_string (w , PROGRAM_API_VERSION);
	json_key (w , "info");
	json_string (w , "/v1/info");
	json_key (w , "health");
	json_string (w , "/v1/health");
	json_key (w , "message");
	json_string (w , "Rubik's cube solving engine. GET /v1/info describes every endpoint.");
	json_end_object (w);
	api_finish (&j , res , 200);
}

static void html_text (StrBuf * out , const char * s)
{
	for (; *s != '\0'; s++)
	{
		if (*s == '&') strbuf_printf (out , "&amp;");
		else if (*s == '<') strbuf_printf (out , "&lt;");
		else if (*s == '>') strbuf_printf (out , "&gt;");
		else if (*s == '"') strbuf_printf (out , "&quot;");
		else strbuf_printf (out , "%c" , *s);
	}
}

static void html_link (StrBuf * out)
{
	strbuf_printf (out , "<a href=\"");
	html_text (out , PROGRAM_INFO_URL);
	strbuf_printf (out , "\" dir=\"ltr\">");
	html_text (out , PROGRAM_INFO_URL);
	strbuf_printf (out , "</a>");
}

void api_home (HttpResponse * res)
{
	StrBuf * b = &res -> buf;
	strbuf_printf (b ,
	"<!doctype html>\n<html lang=\"fa\" dir=\"rtl\">\n<head>\n<meta charset=\"utf-8\">\n"
	"<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">\n"
	"<title>%s %s</title>\n<style>\n"
	"body{margin:0;min-height:100vh;display:flex;align-items:center;justify-content:center;"
	"background:#0b1020;color:#eef4ff;font:16px/1.9 system-ui,Tahoma,sans-serif}\n"
	"main{max-width:36rem;margin:1rem;padding:1.5rem 2rem;background:#151f35;border:1px solid #26334e;border-radius:16px}\n"
	"h1{margin:0;font-size:1.4rem}small{color:#94a3b8}a{color:#7c9cff;overflow-wrap:anywhere}\n"
	"hr{border:0;border-top:1px solid #26334e;margin:1.2rem 0}\n"
	"</style>\n</head>\n<body>\n<main>\n" , PROGRAM_NAME , PROGRAM_VERSION);

	strbuf_printf (b , "<h1 dir=\"ltr\">%s</h1>\n<small>نسخه‌ی %s</small>\n" , PROGRAM_NAME , PROGRAM_VERSION);

	strbuf_printf (b ,
	"<p>این برنامه موتور حل مکعب روبیک ۳×۳×۳ است. وضعیت مکعب را از برنامه‌های دیگر (مثلاً نمایش‌دهنده‌ی "
	"<a href=\"%s\" target=\"_blank\" rel=\"noopener noreferrer\"><bdi>%s</bdi></a>) می‌گیرد و راه‌حل آن را در چهار سطح تفکر برمی‌گرداند.</p>\n<p>برای خواندن اطلاعات بیشتر به این لینک مراجعه کنید:<br>\n" ,
	COMPANION_PROGRAM , COMPANION_PROGRAM);

	html_link (b);

	strbuf_printf (b ,
	"</p>\n<hr>\n<div lang=\"en\" dir=\"ltr\">\n"
	"<p>This is a 3×3×3 Rubik’s cube solving engine. Other programs (such as the viewer "
	"<a href=\"%s\" target=\"_blank\" rel=\"noopener noreferrer\">%s</a>) send it a cube "
	"and get the solution back, at one of four thinking levels.</p>\n<p>Read more here:<br>\n" ,
	COMPANION_PROGRAM , COMPANION_PROGRAM);

	html_link (b);

	strbuf_printf (b , "</p>\n</div>\n</main>\n</body>\n</html>\n");

	http_response_use_buf (res , 200 , "text/html; charset=utf-8");
}

void api_health (const ApiContext * ctx , HttpResponse * res)
{
	(void) ctx;
	ApiJson j;
	api_begin (&j , res);
	json_begin_object (&j.w);
	json_key (&j.w , "status");
	json_string (&j.w , "ok");
	json_key (&j.w , "version");
	json_string (&j.w , PROGRAM_VERSION);
	json_end_object (&j.w);
	api_finish (&j , res , 200);
}

void api_info (const ApiContext * ctx , HttpResponse * res)
{
	ApiJson j;
	api_begin (&j , res);
	JsonWriter * w = &j.w;
	JobStats st;
	jobstore_stats (ctx -> jobs , &st);
	json_begin_object (w);
	json_key (w , "name");
	json_string (w , PROGRAM_NAME);
	json_key (w , "version");
	json_string (w , PROGRAM_VERSION);
	json_key (w , "api");
	json_string (w , PROGRAM_API_VERSION);
	json_key (w , "metric");
	json_string (w , "HTM");
	json_key (w , "metric_description");
	json_string (w , "half-turn metric: a 180 degree turn (R2) counts as one move; no cube needs more than 20");
	json_key (w , "cube_format");
	json_begin_object (w);
	json_key (w , "length");
	json_int (w , N_FACELETS);
	json_key (w , "face_order");
	json_string (w , "URFDLB");
	json_key (w , "solved");
	json_string (w , "UUUUUUUUURRRRRRRRRFFFFFFFFFDDDDDDDDDLLLLLLLLLBBBBBBBBB");
	json_key (w , "description");
	json_string (w , "54 stickers, 9 per face, faces in the order U R F D L B, each face row by row "
	"as seen from outside (U with B on top, D with F on top). Any six distinct symbols "
	"may be used: the centre sticker of every face (index 4, 13, 22, 31, 40, 49) names its colour.");
	json_key (w , "centers");
	json_begin_array (w);
	static const int centers [6] = { 4 , 13 , 22 , 31 , 40 , 49 };
	for (int i = 0; i < 6; i++) json_int (w , centers [i]);
	json_end_array (w);
	json_end_object (w);
	json_key (w , "notation");
	json_begin_object (w);
	json_key (w , "moves");
	json_begin_array (w);
	for (int m = 0; m < N_MOVES; m++) json_string (w , move_name ((Move) m));
	json_end_array (w);
	json_key (w , "description");
	json_string (w , "Singmaster notation; X = clockwise quarter turn seen from outside, X' = counter-clockwise, X2 = half turn");
	json_end_object (w);
	json_key (w , "levels");
	json_begin_array (w);
	static const char * typical [5] = { "" , "120-270 (about 190)" , "100-160 (about 130)" , "60-90 (about 75)" ,
		"shortest possible (17.7 on average, at most 20)" };
	static const char * guarantee [5] = { "" , "none: a long but always valid solution (layer-by-layer method)" ,
		"never longer than level 1; aims 1/3 of the way from level 1 to the shortest" ,
		"never longer than level 1; aims 2/3 of the way from level 1 to the shortest" ,
		"optimal whenever the search finishes within the time limit" };
	for (int l = LEVEL_MIN; l <= LEVEL_MAX; l++)
	{
		json_begin_object (w);
		json_key (w , "id");
		json_int (w , l);
		json_key (w , "name");
		json_string (w , level_name (l));
		json_key (w , "description");
		json_string (w , level_description (l));
		json_key (w , "default_time_limit_ms");
		json_number (w , level_default_time_ms (l));
		json_key (w , "typical_length");
		json_string (w , typical [l]);
		json_key (w , "guarantee");
		json_string (w , guarantee [l]);
		json_key (w , "needs_tables");
		json_bool (w , l == 4);
		json_end_object (w);
	}
	json_end_array (w);
	json_key (w , "delivery");
	json_begin_object (w);
	json_key (w , "all_at_once");
	json_string (w , "POST /v1/solve  (omit 'limit')");
	json_key (w , "n_at_a_time");
	json_string (w , "POST /v1/solve with limit=n, then POST /v1/jobs/{id}/next with count=n");
	json_key (w , "step_by_step");
	json_string (w , "POST /v1/jobs then POST /v1/jobs/{id}/next with count=1; or call /v1/solve with limit=1 on the current cube each time");
	json_end_object (w);
	json_key (w , "defaults");
	json_begin_object (w);
	json_key (w , "level");
	json_int (w , ctx -> default_level);
	json_key (w , "port");
	json_int (w , ctx -> port);
	json_end_object (w);
	json_key (w , "limits");
	json_begin_object (w);
	json_key (w , "max_time_limit_ms");
	json_number (w , st.max_time_ms);
	json_key (w , "solver_threads");
	json_int (w , st.solver_threads);
	json_key (w , "search_threads");
	json_int (w , st.search_threads);
	json_key (w , "search_processes");
	json_int (w , st.search_processes);
	json_key (w , "max_body_bytes");
	json_int (w , HTTP_MAX_BODY);
	json_end_object (w);
	json_key (w , "tables");
	write_tables (w , ctx);
	json_key (w , "endpoints");
	json_begin_array (w);
	for (size_t i = 0; i < API_ROUTE_COUNT; i++)
	{
		json_begin_object (w);
		json_key (w , "method");
		json_string (w , API_ROUTES [i].method);
		json_key (w , "path");
		json_string (w , API_ROUTES [i].pattern);
		json_key (w , "summary");
		json_string (w , API_ROUTES [i].summary);
		json_end_object (w);
	}
	json_end_array (w);
	json_end_object (w);
	api_finish (&j , res , 200);
}

void api_status (const ApiContext * ctx , HttpResponse * res)
{
	ApiJson j;
	api_begin (&j , res);
	JsonWriter * w = &j.w;
	JobStats st;
	jobstore_stats (ctx -> jobs , &st);
	long cpus = sysconf (_SC_NPROCESSORS_ONLN);
	json_begin_object (w);
	json_key (w , "uptime_s");
	json_number (w , (now_ms () - ctx -> started_ms) / 1000.0);
	json_key (w , "cpus");
	json_int (w , cpus > 0 ? cpus : 1);
	json_key (w , "jobs");
	json_begin_object (w);
	json_key (w , "total");
	json_int (w , (long long) st.total);
	json_key (w , "queued");
	json_int (w , (long long) st.queued);
	json_key (w , "running");
	json_int (w , (long long) st.running);
	json_key (w , "finished");
	json_int (w , (long long) st.finished);
	json_end_object (w);
	json_key (w , "tables");
	write_tables (w , ctx);
	json_end_object (w);
	api_finish (&j , res , 200);
}
