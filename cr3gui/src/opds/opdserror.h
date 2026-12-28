// Why a catalog or a book did not come: the answer of the server (its HTTP code and its text) or
// the failure of the connection, told as one of a few causes a reader can act on.
//
// Depends on nothing but the standard library: built and run on a PC as it is.
#ifndef OPDSERROR_H
#define OPDSERROR_H

#include <string>

namespace opds {

enum Failure {
    FAIL_NONE = 0,      // nothing wrong is seen in the code and the text
    FAIL_NO_HOST,       // the name of the server is not found
    FAIL_NO_CONNECT,    // the server does not take connections
    FAIL_TIMEOUT,       // no answer in time
    FAIL_SECURE,        // the secure connection could not be made
    FAIL_BROKEN,        // the connection was broken before the answer was whole
    FAIL_OVERLOADED,    // 503, 509, or an error page that says so
    FAIL_TOO_MANY,      // 429
    FAIL_SERVER,        // the other 5xx, or the text of a fault of the server
    FAIL_NOT_FOUND,     // 404, 410
    FAIL_BLOCKED,       // 451
    FAIL_LOGIN,         // 401, 403
    FAIL_REFUSED,       // the other 4xx
    FAIL_ROBOT_CHECK,   // a page that wants to see that a person asks
    FAIL_WEB_PAGE,      // a web page that tells no cause
    FAIL_EMPTY          // an answer without a text
};

// curlCode: 0 when the transfer ended well. httpCode: 0 when there was no answer. body: the text of
// the answer, its beginning is enough. A catalog that begins as one is FAIL_NONE.
Failure whyFailed(int curlCode, long httpCode, const std::string & body);

// The message, in English: the key of its translation. Empty for FAIL_NONE.
const char * failureText(Failure failure);

} // namespace opds

#endif // OPDSERROR_H
