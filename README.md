*This project has been created as part of the 42 curriculum by joandre-, vamachad.*

# Webserv

## Description

Webserv is a fully functional HTTP/1.x server written in **C++98**, built from scratch as part of the 42 School curriculum.

The goal of this project is to understand how web servers work internally by implementing core HTTP features manually, without using external web frameworks or networking libraries.

The project emphasizes:

- Socket programming
- Non-blocking I/O
- I/O multiplexing using `poll()`
- HTTP request parsing
- CGI execution
- Configuration file parsing
- Resource management
- Stability under stress

The server supports multiple virtual servers, configurable routes (`location` blocks), static file serving, file uploads, directory listing (autoindex), custom error pages, and CGI execution based on file extensions.

The implementation follows the constraints of the subject:

- C++98 standard
- Single multiplexing mechanism (`poll()`)
- No external networking frameworks
- Proper handling of partial reads and writes
- Stability under heavy load

---

## Features

- Non-blocking server using `poll()`
- Multiple servers and ports from a single configuration file
- Supported HTTP methods:
  - GET
  - POST
  - DELETE
  - HEAD
- Static file serving
- Directory listing (autoindex)
- Configurable index file
- Route-level method restrictions
- Custom error pages
- Configurable `client_max_body_size`
- Multipart file uploads
- File deletion endpoint
- CGI support (`.py`, `.sh`, `.php`, `.rb`, `.pl`)
- Proper CGI environment variables handling
- Chunked transfer decoding
- Keep-alive connection support

---

## Instructions

### Compilation

```bash
make
```

The project compiles with:

- `c++`
- `-Wall -Wextra -Werror`
- `-std=c++98`

To clean:

```bash
make clean
make fclean
```

---

### Running the Server

```bash
./webserv
```

By default, the server loads:

```
config/default.conf
```

To use a custom configuration file:

```bash
./webserv path/to/config.conf
```

---

## Configuration File

The configuration file follows an nginx-inspired syntax:

```nginx
server {
    host 127.0.0.1;
    listen 8080;
    root ./www;
    index index.html;

    location /scripts {
        cgi_extension .py .sh .php .rb .pl;
        cgi_path /usr/bin/python3 /bin/bash /usr/bin/php-cgi /usr/bin/ruby /usr/bin/perl;
    }
}
```

### Supported Directives

- `host`
- `listen`
- `root`
- `server_name`
- `index`
- `autoindex`
- `allow_methods`
- `client_max_body_size`
- `error_page`
- `location`
- `upload_to`
- `redirect`
- `cgi_extension`
- `cgi_path`

---

## Basic Usage Examples

### Static File

```bash
curl -i http://127.0.0.1:8080/
```

### Autoindex (if enabled)

```bash
curl -i http://127.0.0.1:8080/some_directory/
```

### File Upload (multipart/form-data)

```bash
curl -i -X POST \
  -F "file=@example.png" \
  http://127.0.0.1:8080/upload
```

### Delete File

```bash
curl -i -X DELETE \
  "http://127.0.0.1:8080/delete?file=example.png"
```

### CGI Execution

```bash
curl -i http://127.0.0.1:8080/scripts/run.py
```

---

## Technical Architecture

The project is structured around the following components:

- **Server** — Creates and manages listening sockets.
- **WebServ** — Main event loop using `poll()`.
- **HttpRequest** — Parses HTTP requests.
- **Parser / Config** — Parses the configuration file.
- **RequestHandler** — Resolves routes and generates responses.
- **Cgi** — Manages CGI processes, pipes, and environment variables.

All sockets and CGI pipes are handled within a single `poll()` loop.

---

## Project Structure

```
includes/        → Header files
src/             → Implementation files
config/          → Configuration files
www/             → Static website root
Makefile
```

---

## Resources

### Official References

- RFC 7230 — HTTP/1.1 Message Syntax and Routing
- RFC 7231 — HTTP/1.1 Semantics and Content
- RFC 3875 — CGI Version 1.1
- Beej's Guide to Network Programming
- `man 2 socket`
- `man 2 bind`
- `man 2 listen`
- `man 2 accept`
- `man 2 poll`
- `man 2 fork`
- `man 2 execve`

---

## AI Usage Disclosure

AI tools (ChatGPT) were used during development for:

- Concept clarification (HTTP protocol, CGI, `poll()` behavior)
- Understanding edge cases (chunked encoding, partial reads and writes)
- Brainstorming stress testing scenarios
- Generating test cases with `curl`
- Debugging logic explanations

All final code was reviewed, tested, and adapted manually to meet project constraints and 42 norm standards.

No external code was directly integrated without understanding or modification.
