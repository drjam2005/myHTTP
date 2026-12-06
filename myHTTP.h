#pragma once
#ifndef MY_HTTP_H
#define MY_HTTP_H

#include <stdint.h>
#include <stdarg.h>
#include <assert.h>
#include <errno.h>
#include <sys/socket.h>
#include <stdio.h>
#include <stdbool.h>
#include <netdb.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

typedef struct {
	char* key;
	char* value;
} myHTTP_Header;

typedef struct {
	int socketfd;

	// response
	// start_line
	char* protocol;
	int status_code;
	char* reason_phrase;

	// headers
	myHTTP_Header* headers;
	size_t header_count;

	// body
	char* body;
	size_t body_length;
} myHTTP;

typedef enum {
	myHTTP_METHOD_GET,
	myHTTP_METHOD_POST,
	myHTTP_METHOD_COUNT
} myHTTP_METHOD;

static ssize_t myHTTP_recvAll(int socketfd, void* buffer, size_t expectedSize, int flags);
static ssize_t myHTTP_sendAll(int socketfd, const void* buffer, size_t expectedSize, int flags);

static bool myHTTP_send_cstr_sized(myHTTP* http, const char* str, size_t size);
static bool myHTTP_send_cstr(myHTTP* http, const char* str);
const char* myHTTP_method_as_cstr(myHTTP_METHOD method);
static char *myHTTP_TextFormat(const char *fmt, ...);

// Pass a hostname or IP address and a separate numeric port.
bool myHTTP_init_connection(myHTTP* http, const char* addr, const char* port);
bool myHTTP_close_connection(myHTTP* http);

void myHTTP_req_start_f(myHTTP* http, myHTTP_METHOD method, const char* target, const char* protocol, size_t querieCount, const char** queries);
#define myHTTP_req_start(http, method, target, protocol, ...) \
    myHTTP_req_start_f(http, method, target, protocol, sizeof((const char*[]){__VA_ARGS__}) / sizeof(const char*), (const char*[]){__VA_ARGS__})

void myHTTP_req_end(myHTTP* http);

void myHTTP_req_header(myHTTP* http, const char* key, const char* value);
void myHTTP_req_header_content_len(myHTTP* http, size_t content_len); // weird hack
void myHTTP_req_header_end(myHTTP* http);

void myHTTP_req_body_sized(myHTTP* http, char* data, size_t size);
void myHTTP_req_body(myHTTP* http, char* data);

void myHTTP_free_res(myHTTP http);

#endif // MY_HTTP_H

/* MY_HTTP_IMPLEMENTATION */ 

#ifdef MY_HTTP_IMPLEMENTATION
bool myHTTP_init_connection(myHTTP* http, const char* address, const char* port) {
    char* end;
    long portNum = strtol(port, &end, 10);
    http->socketfd = -1;

    if (*end != '\0' || portNum < 1 || portNum > 65535) {
        fprintf(stderr, "Invalid port: %s\n", port);
        return false;
    }

    char service[6];
    snprintf(service, sizeof(service), "%u", (unsigned)portNum);
    struct addrinfo hints = {
        .ai_family = AF_UNSPEC,
        .ai_socktype = SOCK_STREAM,
        .ai_flags = AI_NUMERICSERV,
    };
    struct addrinfo* addresses;
    int result = getaddrinfo(address, service, &hints, &addresses);
    if (result != 0) {
        fprintf(stderr, "Could not resolve %s: %s\n", address, gai_strerror(result));
        return false;
    }

    int last_error = 0;
    for (struct addrinfo* addr = addresses; addr; addr = addr->ai_next) {
        int fd = socket(addr->ai_family, addr->ai_socktype, addr->ai_protocol);
        if (fd == -1) {
            last_error = errno;
            continue;
        }

        if (connect(fd, addr->ai_addr, addr->ai_addrlen) == 0) {
            http->socketfd = fd;
            break;
        }

        last_error = errno;
        close(fd);
    }
    freeaddrinfo(addresses);

    if (http->socketfd == -1) {
        fprintf(stderr, "Could not connect to %s:%s: %s\n",
                address, service, strerror(last_error));
        return false;
    }
    return true;
}

bool myHTTP_close_connection(myHTTP* http) {
	return close(http->socketfd) != -1;
}

void myHTTP_req_start_f(myHTTP* http, myHTTP_METHOD method, const char* target, const char* protocol, size_t queryCount, const char** queries) {
	char* buffer = myHTTP_TextFormat("%s %s", myHTTP_method_as_cstr(method), target);
	if(queryCount) buffer = myHTTP_TextFormat("%s?", buffer);
	for(int i = 0; i < queryCount; ++i) {
		buffer = myHTTP_TextFormat("%s%s%s", buffer, queries[i], (i + 1 == queryCount) ? myHTTP_TextFormat(" %s", protocol) : "&");
	}
	if(!queryCount) buffer = myHTTP_TextFormat("%s %s", buffer, protocol);
	buffer = myHTTP_TextFormat("%s\r\n", buffer);

	fprintf(stdout, "buff: %s\n", buffer);
	myHTTP_send_cstr(http, buffer);
	free(buffer);
}

void myHTTP_req_end(myHTTP* http) {
	// also recieve response
	char* buffer = NULL;
	size_t bufferSize = 0;
	size_t lineIndex = 0;

	bool parsedStart = false;

	bool bodyExists = false;
	int content_length = 0;


	while (1) {
		char chr;
		int res = recv(http->socketfd, &chr, 1, 0);
		if (res <= 0) break;
		char* resized = (char*)realloc(buffer, bufferSize + 2);
		if (!resized)
			break;

		buffer = resized;
		buffer[bufferSize++] = chr;
		buffer[bufferSize] = '\0';

		// Parse line by line
		if (bufferSize >= 2) {
			const char* lineStart = buffer + lineIndex;
			const char* lineEnd = strstr(lineStart, "\r\n");

			if (lineEnd && !parsedStart) {
				// Parse status line: HTTP/1.1 200 OK
				const char* firstSpace = (const char*)memchr(lineStart, ' ', lineEnd - lineStart);
				if (!firstSpace)
					break;
				const char* secondSpace = (const char*)memchr(firstSpace + 1, ' ', lineEnd - (firstSpace + 1));
				if (!secondSpace)
					break;

				size_t protocolLen = firstSpace - lineStart;
				size_t statusLen = secondSpace - (firstSpace + 1);
				size_t reasonLen = lineEnd - (secondSpace + 1);

				http->protocol = strndup(lineStart, protocolLen);
				char* status_code_str = strndup(firstSpace + 1, statusLen);
				http->status_code = atoi(status_code_str);
				free(status_code_str);
				http->reason_phrase = strndup(secondSpace + 1, reasonLen);

				if (!http->protocol || !http->reason_phrase)
					break;

				parsedStart = true;
				lineIndex += lineEnd - lineStart + 2;
			}
			else if (lineEnd && parsedStart) {
				size_t lineEndSize = lineEnd - lineStart;

				if (lineEndSize == 0) {
					lineIndex += 2; break;
				}

				// Check Content-Length
				if (lineEndSize >= 15 &&
						strncasecmp(lineStart, "Content-Length:", 15) == 0) {

					const char* value = lineStart + 15;

					while (value < lineEnd && (*value == ' ' || *value == '\t'))
						value++;

					bodyExists = true;
					content_length = atoi(value);
					http->body_length = content_length;
				}

				// Parse header
				const char* colon = (const char*)memchr(lineStart, ':', lineEndSize);

				if (!colon) break;

				size_t keyLen = colon - lineStart;
				const char* valueStart = colon + 1;
				while (valueStart < lineEnd &&
						(*valueStart == ' ' || *valueStart == '\t'))
					valueStart++;

				size_t valueLen = lineEnd - valueStart;

				myHTTP_Header header = {0};
				header.key = strndup(lineStart, keyLen);
				header.value = strndup(valueStart, valueLen);

				if (!header.key || !header.value) {
					free(header.key);
					free(header.value);
					break;
				}

				http->headers = (myHTTP_Header*)reallocarray(http->headers, http->header_count + 1, sizeof(myHTTP_Header));
				http->headers[http->header_count++] = header;

				lineIndex += lineEndSize + 2;
			}
		}
	}

	if (bodyExists && content_length >= 0) {
		http->body = (char*)malloc((size_t)content_length + 1);
		if (http->body) {
			if (myHTTP_recvAll(http->socketfd, http->body, content_length, 0) == content_length) {
				http->body[content_length] = '\0';
			} else {
				free(http->body);
				http->body = NULL;
			}
		}
	}
}

void myHTTP_req_header(myHTTP* http, const char* key, const char* value) {
	char* buffer = myHTTP_TextFormat("%s: %s\r\n", key, value);
	myHTTP_send_cstr(http, buffer);
	free(buffer);
}
void myHTTP_req_header_content_len(myHTTP* http, size_t content_len) {
	myHTTP_req_header(http, "Content-Length", myHTTP_TextFormat("%zu", content_len));
}
void myHTTP_req_header_end(myHTTP* http) {
	myHTTP_send_cstr(http, "\r\n");
}

void myHTTP_req_body_sized(myHTTP* http, char* data, size_t size) {
	myHTTP_send_cstr_sized(http, data, size);
}
void myHTTP_req_body(myHTTP* http, char* data) {
	myHTTP_send_cstr(http, data);
}

// helper functions

static ssize_t myHTTP_recvAll(int socketfd, void* buffer, size_t expectedSize, int flags) {
	size_t currentRecievedSize = 0;

	while(currentRecievedSize < expectedSize) {
		ssize_t res = recv(socketfd, (uint8_t*)buffer + (currentRecievedSize), expectedSize - currentRecievedSize, flags);
		if (res < 0) {
			if (errno == EINTR) continue;
			return res;
		}
		if (res == 0) {
			if (currentRecievedSize > 0) {
				errno = ECONNRESET;
				return -1;
			}
			return 0;
		}

		currentRecievedSize += res;
	}

	return currentRecievedSize;
}

static ssize_t myHTTP_sendAll(int socketfd, const void* buffer, size_t expectedSize, int flags) {
	size_t currentSentSize = 0;
#ifdef MSG_NOSIGNAL
	flags |= MSG_NOSIGNAL;
#endif
	while(currentSentSize < expectedSize) {
		ssize_t res = send(socketfd, (uint8_t*)buffer + (currentSentSize), expectedSize - currentSentSize, flags);
		if (res < 0) {
			if (errno == EINTR) continue;
			return res;
		}
		if (res == 0) return res;

		currentSentSize += res;
	}

	return currentSentSize;
}

static bool myHTTP_send_cstr_sized(myHTTP* http, const char* str, size_t size) {
	return myHTTP_sendAll(http->socketfd, str, size, 0) == size;
}

static bool myHTTP_send_cstr(myHTTP* http, const char* str) {
	size_t size = strlen(str);
	return myHTTP_send_cstr_sized(http, str, size);
}

const char* myHTTP_method_as_cstr(myHTTP_METHOD method) {
	switch(method) {
		case myHTTP_METHOD_GET:
			return "GET";
		case myHTTP_METHOD_POST:
			return "POST";
		default:
			assert(0 && "only GET and POST are allowed\n");
	}

	return NULL;
}

static char *myHTTP_TextFormat(const char *fmt, ...) {
    va_list args, args_copy;
    va_start(args, fmt);
    va_copy(args_copy, args);

    int needed = vsnprintf(NULL, 0, fmt, args);
    va_end(args);
    if (needed < 0) {
        va_end(args_copy);
        return NULL;
    }

    char *buf = (char*)malloc((size_t)needed + 1);
    if (!buf) {
        va_end(args_copy);
        return NULL;
    }

    vsnprintf(buf, (size_t)needed + 1, fmt, args_copy);
    va_end(args_copy);
    return buf;
}

void myHTTP_free_res(myHTTP http) {
	if(http.body) free(http.body);
	if(http.protocol) free(http.protocol);
	if(http.reason_phrase) free(http.reason_phrase);
	for(int i = 0; i < http.header_count; ++i) {
		free(http.headers[i].key);
		free(http.headers[i].value);
	}
}

#endif
