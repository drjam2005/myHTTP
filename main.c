#define MY_HTTP_IMPLEMENTATION
#include "myHTTP.h"

int main(void) {
	myHTTP http = {0};
	const char* body = "hello po <h1>bro</h1>\n";

	myHTTP_init_connection(&http, "127.0.0.1", "6767");

	myHTTP_req_start(&http, myHTTP_METHOD_GET , "/", "HTTP/1.1");
	{
		myHTTP_req_header(&http, "Hello", "Hi");
		myHTTP_req_header(&http, "Bro", "Yo");
		myHTTP_req_header_content_len(&http, strlen(body));
		myHTTP_req_header_end(&http);

		myHTTP_req_body(&http, (char*)body);
	}
	myHTTP_req_end(&http);

	fprintf(stdout, "%s %d %s\n", http.protocol, http.status_code, http.reason_phrase);

	for(int i = 0; i < http.header_count; ++i) {
		fprintf(stdout, "[%s] = %s\n", http.headers[i].key, http.headers[i].value);
	}

	if(http.body) {
		fprintf(stdout, "body:\n%s\n", http.body);
	}

	return 0;
}
