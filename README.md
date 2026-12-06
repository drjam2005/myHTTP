# myHTTP (Single-Header immediate-style HTTP client)

Example Usage
```c
#define MY_HTTP_IMPLEMENTATION
#include "myHTTP.h"

int main(void) {
    myHTTP http = {0};
    const char* body = "my body content...\n";

    // either initialize connection from library, 
    // or just do http.socketfd = (your socketFD);
    myHTTP_init_connection(&http, "http://httpbin.org", "80");
    // http.socketfd = (mySocketFD);

    myHTTP_req_start(&http, myHTTP_METHOD_GET , "/post", "HTTP/1.1"); // start line
    // one can also optionally send params by appending it with "key=value"...
    // myHTTP_req_start(&http, myHTTP_METHOD_GET , "/post", "HTTP/1.1", "key1=value1", "key2=value2", ...); 
    // or just append them straight to the target
    // myHTTP_req_start(&http, myHTTP_METHOD_GET , "/post?key1=value1&key2=value2", "HTTP/1.1");
    // but not both!
    {
        myHTTP_req_header(&http, "myKey", "myValue"); // header to send
        myHTTP_req_header(&http, "Hello", "Hi");      // header to send
        myHTTP_req_header(&http, "Bro", "Yo");        // header to send
        myHTTP_req_header_content_len(&http, strlen(body)); // optionally pass the 
                                                            // Content-Length: (size_t) len
        myHTTP_req_header_end(&http);                 // end with extra "\r\n"

        myHTTP_req_body(&http, (char*)body);          // pass body data
    }
    myHTTP_req_end(&http);                            // this then fills the contents 
                                                      // within http (see struct definition)

    {
        // HTTP/1.1 200 OK
        fprintf(stdout, "%s %d %s\n", http.protocol, http.status_code, http.reason_phrase);

        // Key: Value
        // ...
        for(int i = 0; i < http.header_count; ++i)
            fprintf(stdout, "%s: %s\n", http.headers[i].key, http.headers[i].value);

        // Body
        if(http.body)
            fprintf(stdout, "body:\n%s\n", http.body);
    }

    myHTTP_free_res(http); // frees the contents of the response,
                           // but still keeps connection

    return 0;
}
```
