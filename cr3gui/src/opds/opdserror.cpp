// Why a catalog or a book did not come (opdserror.h).
#include "opdserror.h"
#include <string.h>

// (the strings of failureText are looked for by the translations: marked, not translated here)
#ifndef N_
#define N_(s) s
#endif

namespace opds {

namespace {

// Lower case for Latin and for Russian and Ukrainian letters in UTF-8.
std::string lower(const std::string & s)
{
    std::string r = s;
    for (size_t i = 0; i < r.size(); i++) {
        const unsigned char c = (unsigned char)r[i];
        if (c >= 'A' && c <= 'Z') {
            r[i] = (char)(c - 'A' + 'a');
        } else if (c == 0xD0 && i + 1 < r.size()) {
            const unsigned char d = (unsigned char)r[i + 1];
            if (d >= 0x90 && d <= 0x9F) {
                r[i + 1] = (char)(d + 0x20);
            } else if (d >= 0xA0 && d <= 0xAF) {
                r[i] = (char)0xD1;
                r[i + 1] = (char)(d - 0x20);
            }
            i++;
        }
    }
    return r;
}

// The words a reader of the page would see: no tags, no scripts, no styles; spaces made single.
// (text: lower case already)
std::string visibleText(const std::string & text)
{
    std::string r;
    for (size_t i = 0; i < text.size();) {
        if (text[i] == '<') {
            const char * skip = text.compare(i, 7, "<script") == 0 ? "</script"
                    : text.compare(i, 6, "<style") == 0 ? "</style" : NULL;
            if (skip != NULL) {
                i = text.find(skip, i);
                if (i == std::string::npos)
                    break;
            }
            i = text.find('>', i);
            if (i == std::string::npos)
                break;
            i++;
            if (!r.empty() && r[r.size() - 1] != ' ')
                r += ' ';
            continue;
        }
        const char c = text[i++];
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            if (!r.empty() && r[r.size() - 1] != ' ')
                r += ' ';
        } else {
            r += c;
        }
    }
    return r;
}

bool hasOneOf(const std::string & text, const char * const * words)
{
    for (; *words; words++)
        if (text.find(*words) != std::string::npos)
            return true;
    return false;
}

const char * const ROBOT_WORDS[] = {
    "just a moment", "checking your browser", "captcha", "not a robot", "verify you are human",
    "enable javascript and cookies", "\xD0\xBD\xD0\xB5 \xD1\x80\xD0\xBE\xD0\xB1\xD0\xBE\xD1\x82" /* not a robot, Russian */, NULL
};
const char * const OVERLOAD_WORDS[] = {
    "service unavailable", "temporarily unavailable", "service temporarily", "overload", "too many connections",
    "too many requests", "server is busy", "maintenance", "bandwidth limit", "try again later",
    "\xD0\xBF\xD0\xB5\xD1\x80\xD0\xB5\xD0\xB3\xD1\x80\xD1\x83\xD0\xB6\xD0\xB5\xD0\xBD" /* overloaded */,
    "\xD0\xB2\xD1\x80\xD0\xB5\xD0\xBC\xD0\xB5\xD0\xBD\xD0\xBD\xD0\xBE \xD0\xBD\xD0\xB5" /* temporarily not */,
    "\xD1\x82\xD0\xB5\xD1\x85\xD0\xBD\xD0\xB8\xD1\x87\xD0\xB5\xD1\x81\xD0\xBA\xD0\xB8\xD0\xB5 \xD1\x80\xD0\xB0\xD0\xB1\xD0\xBE\xD1\x82" /* technical works */,
    NULL
};
const char * const SERVER_WORDS[] = {
    "backend fetch failed", "guru meditation", "internal server error", "bad gateway", "gateway time", "fatal error", "mysql", "database error",
    "database connection", "can't connect to", "uncaught exception", "web server is down",
    "connection timed out", "origin is unreachable", NULL
};

// The number of an error page: "Error 503 Backend fetch failed" (Varnish, the cache in front of
// Flibusta), "502 Bad Gateway" (nginx). The first words of the page only; 0: none.
int codeOfPage(const std::string & text)
{
    size_t i = text.find("error 5");
    if (i != std::string::npos && i < 200)
        i += 6;
    else
        i = text.find_first_not_of(' ');
    if (i == std::string::npos || i + 3 > text.size() || text[i] != '5')
        return 0;
    for (int k = 1; k < 3; k++)
        if (text[i + k] < '0' || text[i + k] > '9')
            return 0;
    if (i + 3 < text.size() && text[i + 3] != ' ')
        return 0;
    return (text[i] - '0') * 100 + (text[i + 1] - '0') * 10 + (text[i + 2] - '0');
}

} // namespace

Failure whyFailed(int curlCode, long httpCode, const std::string & body)
{
    const std::string head = lower(body.substr(0, 16384));
    const size_t feed = head.find("<feed"), html = head.find("<html"), doctype = head.find("<!doctype html");
    const size_t page = html < doctype ? html : doctype;
    const bool isPage = page != std::string::npos && (feed == std::string::npos || page < feed);
    // a catalog, whatever words the names of its books have
    const bool isFeed = feed != std::string::npos && !isPage;
    const std::string text = isFeed ? std::string() : visibleText(head).substr(0, 4000);

    // the check for robots comes with 403, 429, 503 or 200: what the page says is nearer the cause
    if (isPage && (httpCode == 403 || httpCode == 429 || httpCode == 503 || (httpCode >= 200 && httpCode < 300))
            && hasOneOf(text, ROBOT_WORDS))
        return FAIL_ROBOT_CHECK;

    // An answer with an error code tells more than how its transfer ended.
    if (httpCode >= 400) {
        switch (httpCode) {
        case 401: case 403: return FAIL_LOGIN;
        case 404: case 410: return FAIL_NOT_FOUND;
        case 408: return FAIL_TIMEOUT;
        case 429: return FAIL_TOO_MANY;
        case 451: return FAIL_BLOCKED;
        case 503: case 509: case 529: return FAIL_OVERLOADED;
        default: return httpCode >= 500 ? FAIL_SERVER : FAIL_REFUSED;
        }
    }

    // the codes of libcurl, by their numbers: they never change
    switch (curlCode) {
    case 0: break;
    case 5: case 6: return FAIL_NO_HOST;
    case 7: return FAIL_NO_CONNECT;
    case 28: return FAIL_TIMEOUT;
    case 35: case 51: case 53: case 54: case 58: case 59: case 60: case 64: case 66: case 77: case 80: case 83:
        return FAIL_SECURE;
    default: return FAIL_BROKEN;
    }

    // Not a word of the code: the server under load sends its error pages, or a line of text,
    // as if all were well.
    if (isFeed)
        return FAIL_NONE;
    if (text.find_first_not_of(' ') == std::string::npos && !isPage)
        return head.find('<') == std::string::npos ? FAIL_EMPTY : FAIL_NONE;
    const int code = isPage ? codeOfPage(text) : 0;
    if (code != 0)
        return code == 503 || code == 509 || code == 529 ? FAIL_OVERLOADED : FAIL_SERVER;
    if (hasOneOf(text, OVERLOAD_WORDS))
        return FAIL_OVERLOADED;
    if (hasOneOf(text, SERVER_WORDS))
        return FAIL_SERVER;
    return isPage ? FAIL_WEB_PAGE : FAIL_NONE;
}

const char * failureText(Failure failure)
{
    switch (failure) {
    case FAIL_NO_HOST:
        return N_("The server is not found. Check Wi-Fi and the catalog address.");
    case FAIL_NO_CONNECT:
        return N_("The server does not accept connections: it is turned off, or the way to it is closed.");
    case FAIL_TIMEOUT:
        return N_("The server did not answer in time. It is overloaded, or the connection is slow. Try again later.");
    case FAIL_SECURE:
        return N_("A secure connection to the server could not be made.");
    case FAIL_BROKEN:
        return N_("The server broke the connection. It may be overloaded. Try again later.");
    case FAIL_OVERLOADED:
        return N_("The server is overloaded or closed for maintenance. Try again in a few minutes.");
    case FAIL_TOO_MANY:
        return N_("Too many requests to the server. Wait a few minutes and try again.");
    case FAIL_SERVER:
        return N_("The server is unavailable for technical reasons. Try again later.");
    case FAIL_NOT_FOUND:
        return N_("The server does not have this page or file.");
    case FAIL_BLOCKED:
        return N_("The server does not give this page or file for legal reasons.");
    case FAIL_LOGIN:
    case FAIL_REFUSED:
        return N_("The server refused the request.");
    case FAIL_ROBOT_CHECK:
        return N_("The server wants to check that you are not a robot. That works in a web browser only.");
    case FAIL_WEB_PAGE:
        return N_("The server sent a web page in place of the catalog. Check the catalog address.");
    case FAIL_EMPTY:
        return N_("The server sent an empty answer. It may be overloaded. Try again later.");
    default:
        return "";
    }
}

} // namespace opds
