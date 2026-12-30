#ifndef __CURLIT_HEADER_FILE__
#define __CURLIT_HEADER_FILE__
 
#include <map>
#include <string>
#include <vector>
#include <iostream>
 
#include <curl/curl.h>

#define LIB_CURL_COOKIES_FILE "/mnt/ext1/system/config/cr3/cr3_cookies.txt"

using namespace std;

// A request with its own limits and a progress callback (the program update).
struct WebRequest
{
    long connectTimeout;    // seconds
    long timeout;           // seconds for the whole transfer; 0: no limit, a stalled transfer fails
    bool verifyPeer;        // check the certificate of the server
    const char * caInfo;    // file of root certificates; NULL: the default of libcurl
    const char * userAgent; // NULL: none
    const char * accept;    // value of the Accept header; NULL: none
    const char * method;    // "PUT", "POST"...; NULL: GET, or POST when there is a body
    string body;            // sent with the request (JSON of the position sync); empty: none
    vector<string> headers; // more lines of the header, "Name: value"
    // false: a redirect is not followed (libcurl sends the headers above to the new address,
    // another host too: the key of the position sync goes nowhere else); its address is given
    // in redirectUrl, and the caller decides
    bool followRedirects;
    // The servers of the file manager (pb_netsrc.h):
    string user;            // the login: given to libcurl, never written in the address (the address
    string password;        // goes to the log)
    bool anyAuth;           // HTTP: Basic, Digest or NTLM, as the server asks
    const char * caPath;    // folder of root certificates (verifyPeer); NULL: none
    const char * uploadFile;// a file sent as the body: PUT for HTTP, STOR for FTP; POST when method is "POST"
    vector<string> quote;   // FTP commands sent after the login (DELE, MKD, RMD), before the transfer
    bool noBody;            // no transfer of data: the commands of quote only (FTP), or the headers (HTTP)
    bool freshConnection;   // a connection of its own, not one kept from the requests before
    bool activeFtp;         // FTP in the active mode (PORT); passive by default
    // the Content-Type of the body: NULL gives JSON when there is a body; "" sends none
    const char * contentType;
    // called during the transfer with the bytes got and the bytes expected (0: unknown), or with
    // the bytes sent and to send for an upload; false stops the transfer
    bool (*progress)(double now, double total, void * data);
    void * progressData;
    // results
    long httpCode;          // 0 when the address is not HTTP
    int curlCode;           // CURLE_OK (0) on success
    string error;           // text of the libcurl error
    string ftpEntryPath;    // FTP with freshConnection: the folder the login opened
    string redirectUrl;     // followRedirects false: the address a 3xx answer names; empty: none

    WebRequest()
        : connectTimeout(20), timeout(60), verifyPeer(false), caInfo(NULL), userAgent(NULL), accept(NULL),
          method(NULL), followRedirects(true), anyAuth(false), caPath(NULL), uploadFile(NULL), noBody(false),
          freshConnection(false), activeFtp(false), contentType(NULL), progress(NULL), progressData(NULL), httpCode(0), curlCode(0)
    {
    }
};

class web
{
protected:    // User declarations
    static char errorBuffer[CURL_ERROR_SIZE];
    static string buffer;
    static int writer(char *data, size_t size, size_t nmemb, string *buffer);
    static size_t writerBinary(void *ptr, size_t size, size_t nmemb, FILE *stream);
    static string easycurl(const string &url, bool post, const string &postparamstring);
    static bool easycurlBinary(const string &url, bool post, const string &postparamstring, const string &outfilename);
    static string urlencode(const string &c);
    static string char2hex(char dec);    
 
public:        // User declarations
    web(){};
    ~web(){};
    static string post(const string &url, map<string, string> &abbrevs);
    static string get(const string &url, map<string, string> &abbrevs);
    static string get(const string &url);
    static bool getBinary(const string &url, const string &outfilename);
    // Gets the address into body or, when outFile is given, into that file. Redirects are followed.
    // True when the transfer ended without a libcurl error: check rq.httpCode for the answer.
    static bool request(const string &url, WebRequest &rq, string *body, const char *outFile);
    // the libcurl error means the certificate of the server was not accepted
    static bool isCertificateError(int curlCode);
    // A request to an https address with the certificate of the server checked, in the first way
    // that works with the libcurl of the firmware: its own certificates, the folder of the
    // certificates of the firmware, their file (an InkPad 4 with libcurl 7.82 and NSS refused the
    // file: code 77). The way that worked is kept for the next requests. When none of them checks
    // the certificate, the request goes without the check: *checked tells which (NULL: not told).
    // A server whose own certificate is refused, while others are checked, goes without the check
    // alone. Other addresses go as they are. The update of the program and the position sync go
    // this way too: made on their own, their check failed at every request of a reader where none
    // works, and every request was made twice.
    static bool requestChecked(const string &url, WebRequest &rq, string *body, const char *outFile,
                               bool *checked = NULL);
    // the address with its characters that are not letters, digits or "-._~/" written as %XX
    // (a path of a server: "/Книги/a b.fb2" -> "/%D0%9A...%20b.fb2")
    static string escapePath(const string &path);
    // %XX in the text turned back into characters
    static string unescape(const string &text);
    // the file of the root certificates of the firmware; NULL when it has none of the known ones
    static const char * caFile();
    // The host of an address, in lower case, without the scheme, a login written in it, the port and
    // the path: "https://u:p@Host:8080/a" -> "host", "[::1]:80" -> "[::1]". The login of a catalog
    // and the key of the position sync go to the host they were set for only.
    static string hostOf(const string &url);
    // closes the connections kept between the requests; called when the program ends
    static void cleanup();
    // The login and the password of a catalog (the OPDS browser sets them when it opens one): get()
    // and getBinary() send them, by HTTP Basic or Digest as the server asks, only to an address on
    // the host of the address given here; empty user: none.
    static void setCredentials(const string &url, const string &user, const string &password);
    // the HTTP answer of the last get() or getBinary(): 401 or 403 when the server wants a login
    static long lastHttpCode;
    // called now and then while a request waits, by the thread that made it; NULL: nobody asks
    static void (*waiting)();
    // the libcurl code of the last get() or getBinary(): 0 when the transfer ended well
    static int lastCurlCode;
private:
    static string authHost, authUser, authPassword;
    // sets the login on the handle when the address is on the host of the login
    static void applyCredentials(CURL *curl, const string &url);

};
#endif
