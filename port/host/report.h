/* Crash reports, only for players who switched them on (game.ini [Game] CrashReports, 0 by default: Game Options and the
 * launcher). Off: nothing is made, asked or sent. On: after a crash a new process of this program (-report) shows the whole
 * report and asks; only "Yes" sends it, once. A report is put together from the facts named in report.c, never from a log
 * file. The server: recomp-online/reports. A build without its address (lobby_game.h) shows the report but can't send it.
 * Windows only for now. */
#ifndef PORT_REPORT_H
#define PORT_REPORT_H
#include <stdarg.h>
#ifdef __cplusplus
extern "C" {
#endif

void report_log(double seconds, const char* fmt, va_list ap);      /* each line of the log: a few kinds are kept in memory */
void report_graphics(const char* version, const char* renderer);   /* what the graphics driver says it is */
/* the game stops. fmt: the message as it stands in the source, msg: filled in; note: the crash's numbers; moment: where the
 * game was. 1: the player is asked in a new process, so no other message is needed */
int report_offer(const char* fmt, const char* msg, const char* note, const char* moment);
void report_ask(void);                                              /* -report: show, ask, send */

#ifdef __cplusplus
}
#endif
#endif
