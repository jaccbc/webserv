/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   HttpRequest.hpp                                    :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: vamachad <vamachad@student.42lisboa.com    +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2025/12/20 19:10:58 by joandre-          #+#    #+#             */
/*   Updated: 2026/02/10 03:53:27 by vamachad         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#ifndef HTTPREQUEST_HPP
# define HTTPREQUEST_HPP

#include <string>
#include <map>
#include <sstream>
#include <stdexcept>
#include <cstring>
#include <algorithm>
#include <fstream>

struct ServerConfig;

#define RL_MAX 8196 // at least 8000 octects read
#define BODY_MAX (1024 * 10 * 1024) // 10MB
#define HEADER_MAX 100 // max of headers

typedef enum AllowedMethods {
  UNKNOWN,
  INCOMPLETE,
  GET,
  HEAD,
  POST,
  DELETE
} httpMethod;

typedef struct s_HttpRequest {
  httpMethod method;
  bool connect;
  bool reqlineParsed;
  bool headerParsed;
  bool completeParse;
  std::string remote_addr;
  std::string remote_host;
  std::string uri;
  std::string httpVersion;
  std::multimap<std::string, std::string> headers;
  std::string body;
  std::string bodyFile;
  std::size_t bodySize;
  std::size_t bytes_consumed;
  std::string::size_type max_body_size;
  std::string::size_type headerEnd;
  std::string::size_type reqLineEnd;
  std::size_t reqSize;
  std::ofstream* outFile;
  ServerConfig const* cfg;
  void remove();
  void reset();
  // default struct ctor
  s_HttpRequest();
} HttpRequest_t;

class HttpParser {
  private:
    HttpParser();
    HttpParser(HttpParser const&);
    HttpParser& operator=(HttpParser const&);
    ~HttpParser();
  public:
    static std::string getMethodName(const httpMethod);
    static void parse(HttpRequest_t&, std::string&);
    static int hexValue(char c);
};

std::ostream& operator<<(std::ostream&, HttpRequest_t const&);

//excepção customizada, pode passar para o próprio hpp se quiserem e até pode ser útil se formos usar no request handler
class HttpError : public std::exception {
public:
  	HttpError(int status, const std::string& reason)
    : _status(status), _reason(reason) {}
	
	virtual ~HttpError() throw() {}
	
  	int status() const { return _status; }

  	virtual const char* what() const throw() {
    	return _reason.c_str();
  }

private:
  int         _status;
  std::string _reason;
};


#endif
