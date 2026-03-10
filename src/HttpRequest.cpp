/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   HttpRequest.cpp                                    :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: vamachad <vamachad@student.42lisboa.com    +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2025/12/20 19:32:11 by joandre-          #+#    #+#             */
/*   Updated: 2026/02/10 15:25:12 by vamachad         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "../includes/HttpRequest.hpp"
#include "../includes/Config.hpp"
#include <iostream> // for debugging

// helper function to verify the http version
static bool isHttpVersionValid(std::string const& version) {
  if (version.empty()) return false;
  std::string::size_type sep = version.find('/');
  if (sep == std::string::npos) return false;
  std::string num = version.substr(sep+1);
  if (num.empty()) return false;
  size_t dot = 0;
  for (std::string::size_type i = 0; i < num.size(); i++) {
    if (!std::isdigit(num[i]) && !(num[i] == '.')) return false;
    if (num[i] == '.') ++dot;
  }
  return (dot == 1 && (version == "http/1.1" || version == "http/1.0")) ? true : false;
}

// static helper function to lower case strings
static std::string lowerCase(std::string const& s) {
  if (s.empty()) return s;
  std::string low = s;
  std::transform(low.begin(), low.end(), low.begin(), ::tolower);
  return low;
}

// static helper function to trim unwanted chars (toTrim)
// guards against empty strings before and after trim
static void trimmer(std::string& s) {
  if (s.empty()) return ;
  const char* toTrim = " \t\r\n";
  s.erase(0, s.find_first_not_of(toTrim));
  std::string::size_type last = s.find_last_not_of(toTrim);
  if (last++ != std::string::npos)
    s.erase(last);
}

// helper function to trim out quotations
static void quote_trimmer(std::string& s) {
  if (s.empty()) return ;
  std::string::size_type end = s.size() - 1;
  if (end == 0) return ;
  if (s.at(0) == '\'' && s.at(end) == '\'') {
    s.erase(end, 1);
    s.erase(0, 1);
    return ;
  }
  if (s.at(0) == '"' && s.at(end) == '"') {
    s.erase(end, 1);
    s.erase(0, 1);
  }
}
// parses the Content-Length field and checks for errors
static long long parse_content_length(std::string const& s) {
  char* end;
  long long len = std::strtoll(s.c_str(), &end, 10);
  if (*end != '\0')
    return -1; 
  return len;
}

// helper for chunked decoding, returns the decimal conversion of a given hex digit
int HttpParser::hexValue(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
  if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
  return -1;
}

// returns an enum (httpMethod) of allowed methods based on string argument
static httpMethod parse_http_method(std::string& method) {
  trimmer(method);
  quote_trimmer(method);
  if (method.empty()) return INCOMPLETE;
  method = lowerCase(method);
  if (method == "get") return GET;
  else if (method == "post") return POST;
  else if (method == "delete") return DELETE;
  else if (method == "head") return HEAD;
  return UNKNOWN;
}

// helper function to parse the request-line
// Method SP Request-URI SP HTTP-Version CRLF
static void parseRequest(std::string const& rline, HttpRequest_t& request) {
  if (rline.size() > RL_MAX)
    throw HttpError(414, "URI Too Long");
  std::string method;
  std::istringstream stream(rline);
  if (!(stream >> method))
    return ;
  request.method = parse_http_method(method);
  if (request.method == UNKNOWN)
    throw HttpError(501, "Method not implemented");
  if (request.method == INCOMPLETE)
    return ;
  if (!(stream >> request.uri >> request.httpVersion))
    throw HttpError(400, "Bad Request");
  trimmer(request.uri);
  trimmer(request.httpVersion);
  quote_trimmer(request.httpVersion);
  request.httpVersion = lowerCase(request.httpVersion);
}

/* static method to parse http requests from a string buffer */
void HttpParser::parse(HttpRequest_t& request, std::string& buffer) {

  if (request.completeParse) return;
  if (!request.reqlineParsed) {
    // search for request-line CRLF
    request.reqLineEnd = buffer.find("\r\n");
    if (request.reqLineEnd == std::string::npos) {
      // if the requet-line delimiter (CRLF) is not found and
      // the buffer len already passed the request-line limit an exception is thrown
      // else return the request as imcomplete to append more bytes to the buffer
      if (buffer.size() > RL_MAX)
        throw HttpError(414, "URI Too Long");
      request.completeParse = false;
      return;
    }
    // starts to parse the request-line
    parseRequest(buffer.substr(0, request.reqLineEnd), request);
    if (request.method <= INCOMPLETE)
      return ;
    // throws if invalid http version has invalid values
    if (!isHttpVersionValid(request.httpVersion))
      throw HttpError(505, "HTTP Version Not Supported");
    request.reqlineParsed = true;
  }
  if (!request.headerParsed) {
    // starts to parse header contents
    request.headerEnd = buffer.find("\r\n\r\n", request.reqLineEnd+std::strlen("\r\n"));
    if (request.headerEnd == std::string::npos) {
      request.completeParse = false;
      return;
    }
    // defines max body client size based on server/locations config
    request.max_body_size = request.cfg->client_max_body_size;
    const LocationConfig* loc = findLocation(*request.cfg, request.uri);
    if (loc && loc->client_max_body_size >= 0)
      request.max_body_size = loc->client_max_body_size;
    else
      request.max_body_size = request.cfg->client_max_body_size >= 0 ? request.cfg->client_max_body_size : BODY_MAX;
    request.reqSize = request.headerEnd + std::strlen("\r\n\r\n");
    std::string line;
    std::istringstream headerStream(buffer.substr(request.reqLineEnd+std::strlen("\r\n"), request.headerEnd - (request.reqLineEnd+std::strlen("\r\n"))));
    while (std::getline(headerStream, line)) {
      if (line.empty()) continue;
      std::string::size_type sep = line.find(':');
      if (sep == std::string::npos)
        throw HttpError(400, "Bad Request");
      // lower cases key values and leaves pair intact
      std::string name = lowerCase(line.substr(0, sep));
      std::string value = line.substr(sep+1);
      trimmer(name); quote_trimmer(name); trimmer(value);
      // verifies the existance of parsed name
      std::multimap<std::string,std::string>::iterator it = request.headers.find(name);
      if (it == request.headers.end())
        request.headers.insert(std::make_pair(name, value));
      else if (name == "set-cookie") // one entry per cookie
        request.headers.insert(std::make_pair(name, value)); 
      else  // else appends the new value separated with comma
        it->second += "," + value;
      if (request.headers.size() > HEADER_MAX)
        throw HttpError(431, "Request Header fields too large");
    }
    // guards against mandatory host value on http/1.1
    if (request.httpVersion == "http/1.1") {
      // defaults the request to Keep-Alive
      request.connect = true;
      std::multimap<std::string, std::string>::const_iterator it = request.headers.find("host");
      if (it == request.headers.end() || it->second == "")
        throw HttpError(400, "Bad Request");
    }
    // sets the connection persistance
    std::multimap<std::string, std::string>::const_iterator it_conn = request.headers.find("connection");
    if (it_conn != request.headers.end()) {
      if (it_conn->second == "close") request.connect = false;
      else if (it_conn->second == "keep-alive") request.connect = true;
    }
    if (request.headers.find("transfer-encoding") == request.headers.end()) {
      std::multimap<std::string, std::string>::const_iterator it_len = request.headers.find("content-length");
      if (it_len == request.headers.end()) {
        request.reqSize = request.headerEnd + std::strlen("\r\n\r\n");
        request.headerParsed = request.completeParse = true;
        buffer.erase(0, request.reqSize);
        if (request.outFile == NULL) {
          request.outFile = new std::ofstream(request.bodyFile.c_str(), std::ios::out | std::ios::binary);
          request.outFile->close();
        }
        return ;
      }
      long long len = parse_content_length(it_len->second);
      if (len < 0)
  	    throw HttpError(400, "Bad Request");
      request.bodySize = static_cast<std::size_t>(len);
      // guard against out of bounds content-lengths
      if (request.bodySize > request.max_body_size)
        throw HttpError(413, "Payload Too Large");
    }
    request.headerParsed = true;
  }
  if (request.outFile == NULL)
    request.outFile = new std::ofstream(request.bodyFile.c_str(), std::ios::app | std::ios::binary);
  // ------------------------------------------------------------
  // BODY HANDLING: Transfer-Encoding: chunked OR Content-Length
  // ------------------------------------------------------------
  std::multimap<std::string, std::string>::const_iterator it_te;
  it_te = request.headers.find("transfer-encoding");
  if (it_te != request.headers.end()) {
    std::string te = lowerCase(it_te->second); 
    trimmer(te);
    bool isChunked = (te.find("chunked") != std::string::npos);

    if (isChunked) {
      if (request.outFile && !request.outFile->is_open())
        request.outFile->open(request.bodyFile.c_str(), std::ios::out | std::ios::app | std::ios::binary);

      // Loop to process all fully received chunks currently in the buffer
      while (true) {
        // find the end of the chunk size line
        std::size_t lineEnd = buffer.find("\r\n", request.reqSize);
        if (lineEnd == std::string::npos) {
          request.completeParse = false;
          return;
        }
        std::string sizeLine = buffer.substr(request.reqSize, lineEnd - request.reqSize);
        // ignores chunk extensions
        std::size_t semi = sizeLine.find(';');
        if (semi != std::string::npos) sizeLine.erase(semi);
          trimmer(sizeLine);
        if (sizeLine.empty())
          throw HttpError(400, "Bad Request");
        // parse the hex chunk size
        std::size_t chunkSize = 0;
        for (std::size_t i = 0; i < sizeLine.size(); ++i) {
          int hv = HttpParser::hexValue(sizeLine[i]);
          if (hv < 0) throw HttpError(400, "Bad Request");
          chunkSize = (chunkSize << 4) + static_cast<std::size_t>(hv);
        }
        std::size_t chunkStart = lineEnd + 2;
        // handle the final "0" chunk
        if (chunkSize == 0) {
          if (buffer.size() < chunkStart + 2) {
             request.completeParse = false;
             return;
          }
          if (buffer.compare(chunkStart, 2, "\r\n") == 0) {
             buffer.erase(0, chunkStart + 2);
          }
          else {
            std::size_t trailerEnd = buffer.find("\r\n\r\n", chunkStart);
            if (trailerEnd == std::string::npos) {
              request.completeParse = false;
              return;
            }
            buffer.erase(0, trailerEnd + 4);
          }
          request.reqSize = 0;
          request.completeParse = true;
          request.outFile->close();
          return;
        }
        // ensure we have the full chunk payload in the buffer
        if (buffer.size() < chunkStart + chunkSize + 2) {
          request.completeParse = false;
          return;
        }
        request.bytes_consumed += chunkSize;
        if (request.bytes_consumed > request.max_body_size)
           throw HttpError(413, "Payload Too Large");
        if (buffer.compare(chunkStart + chunkSize, 2, "\r\n") != 0)
           throw HttpError(400, "Bad Request");
        // write the completed chunk to disk
        request.outFile->write(buffer.data() + chunkStart, chunkSize);
        // erase the chunk from RAM
        buffer.erase(0, chunkStart + chunkSize + 2);
        request.reqSize = 0; 
      }
    }
  }
  std::multimap<std::string, std::string>::const_iterator it_len = request.headers.find("content-length");
  if (it_len != request.headers.end()) {
    if (request.outFile && !request.outFile->is_open())
      request.outFile->open(request.bodyFile.c_str(), std::ios::out | std::ios::app | std::ios::binary);
    std::string::size_type avail = buffer.size() - request.reqSize;
    std::string::size_type remain = request.bodySize > request.bytes_consumed ?
      request.bodySize - request.bytes_consumed : 0;
    std::string::size_type len = avail < remain ? avail : remain;
    request.outFile->write(buffer.data()+request.reqSize, len);
    buffer.erase(0, request.reqSize + len);
    request.reqSize = 0;
    request.bytes_consumed += len;
    if (request.bodySize > request.bytes_consumed) {
      request.completeParse = false;
      return;
    }
    request.completeParse = true;
    request.outFile->close();
    return;
  }
  // no body
  request.completeParse = true;
  buffer.erase(0, request.reqSize);
  request.outFile->close();
  return;
}



// default object constructor
HttpParser::HttpParser() {}

// copy object constructor
HttpParser::HttpParser(HttpParser const& other) {
  static_cast<void>(other);
}

// object assignment operator
HttpParser& HttpParser::operator=(HttpParser const& other) {
  static_cast<void>(other);
  return *this;
}

void s_HttpRequest::remove() {
  if (outFile) {
    if (outFile->is_open())
      outFile->close();
    delete outFile;
    outFile = NULL;
  }
  std::remove(bodyFile.c_str());
}

void s_HttpRequest::reset() {
  method = UNKNOWN;
  connect = false;
  reqlineParsed = false;
  headerParsed = false;
  completeParse = false;
  uri.clear();
  httpVersion.clear();
  headers.clear();
  body.clear();
  bodySize = 0;
  bytes_consumed = 0;
  headerEnd = 0;
  reqLineEnd = 0;
  reqSize = 0;
  if (outFile) {
    if (outFile->is_open()) {
      outFile->close();
    }
    delete outFile;
    outFile = NULL;
  }
  // truncate the file to 0 bytes
  std::ofstream trunc(bodyFile.c_str(), std::ios::out | std::ios::trunc | std::ios::binary);
  trunc.close();
}

 // default struct ctor
s_HttpRequest::s_HttpRequest()
  : method(UNKNOWN),
    connect(false),
    reqlineParsed(false),
    headerParsed(false),
    completeParse(false),
    bodyFile("./webserv_"),
    bodySize(0),
    bytes_consumed(0),
    max_body_size(0),
    headerEnd(0),
    reqLineEnd(0),
    reqSize(0),
    outFile(NULL),
    cfg(NULL) {
      static size_t count = 0;
      time_t now = time(NULL);
      std::stringstream ss;
      ss << now << "_" << count++;
      bodyFile += ss.str();
    }
  
// object destructor
HttpParser::~HttpParser() { }

// helper function to convert the enum httpMethod to string name
std::string HttpParser::getMethodName(const httpMethod method) {
  switch (method) {
    case UNKNOWN: return "UNKNOWN";
    case INCOMPLETE: return "INCOMPLETE";
    case GET: return "GET";
    case HEAD: return "HEAD";
    case POST: return "POST";
    case DELETE: return "DELETE";
    default:
      return "UNDEFINED";
  }
  return "ERROR";
}

// insertation operator overload to print out HttpRequest_t struct
std::ostream& operator<<(std::ostream& out, HttpRequest_t const& put) {
  out << "\n<<<<<< HTTP REQUEST >>>>>>\nMETHOD: [" << HttpParser::getMethodName(put.method)
  << "]\nURI: [" << put.uri << "]\nHTTP_VERSION: [" << put.httpVersion << "]\n";
  std::multimap<std::string, std::string>::const_iterator it = put.headers.begin();
  if (it != put.headers.end()) out << "\n| HEADERS |\n";
  while (it != put.headers.end()) {
    out << "[" << it->first << "]: [" << it->second << "]\n";
    ++it;
  }
  return out << "<<<< END HTTP REQUEST >>>>\n";
}
