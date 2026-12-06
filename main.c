#define MY_HTTP_IMPLEMENTATION
#include "myHTTP.h"

int main(void) {
    myHTTP http = {0};

	const char* host = "httpbin.org";
    myHTTP_init_connection(&http, host, "80"); // returns true on success

    const char* body = "my body content...\n";
	myHTTP_req_start(&http, myHTTP_METHOD_POST, "/post", "HTTP/1.1");
	{
		myHTTP_req_header(&http, "Host", host);
		myHTTP_req_header(&http, "Content-Type", "text/plain");
		myHTTP_req_header(&http, "Hello", "Hi");
		myHTTP_req_header(&http, "Bro", "Yo");
		myHTTP_req_header_content_len(&http, strlen(body));
		myHTTP_req_header_end(&http);

		myHTTP_req_body(&http, (char*)body);
	}
	myHTTP_req_end(&http);
	myHTTP_close_connection(&http);

	if (!http.protocol || !http.reason_phrase) {
		myHTTP_free_res(http);
		fprintf(stderr, "No valid HTTP response received\n");
		return EXIT_FAILURE;
	}

	fprintf(stdout, "%s %d %s\n", http.protocol, http.status_code, http.reason_phrase);

	for(int i = 0; i < http.header_count; ++i) {
		fprintf(stdout, "[%s] = %s\n", http.headers[i].key, http.headers[i].value);
	}

	if(http.body) {
		fprintf(stdout, "body:\n%s\n", http.body);
	}

	myHTTP_free_res(http);
	return 0;
}
