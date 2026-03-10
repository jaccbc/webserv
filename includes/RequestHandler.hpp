/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   RequestHandler.hpp                                 :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: vamachad <vamachad@student.42lisboa.com    +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/01/04 18:11:37 by joandre-          #+#    #+#             */
/*   Updated: 2026/03/10 00:57:32 by joandre-         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#ifndef REQUESTHANDLER_HPP
# define REQUESTHANDLER_HPP

#include <iostream> //debug
#include <vector>
#include <utility>
#include <fstream>
#include <sstream>
#include <sys/stat.h>
#include <dirent.h>
#include <stdint.h>
#include <limits.h>
#include <string>
#include "HttpRequest.hpp"
#include "Config.hpp"
#include "Server.hpp"

class Cgi;

class RequestHandler {
  private:
    HttpRequest_t const& request;
    ServerConfig const& srvCfg;
    const LocationConfig* localCfg;
    Cgi* cgi;
    typedef std::pair<std::string, std::string> HeaderPair;
    std::vector<HeaderPair> headers;
    std::string response;
    std::string reason;
    std::string body;
    std::string streamFilePath;
    std::streamoff streamFileSize;
    int status_code;
    // private ctors
    RequestHandler& operator=(RequestHandler const&);
    //private helper functions
    std::vector<HeaderPair>::iterator findHeader(std::string const&);
    // request handlers
    void handlePost(std::string const&, std::string const&);
    void handleGet(std::string const&, std::string const&, int);
    void handleDelete(std::string const&);
    void handleHead(const std::string&, std::string const&, const int);
  public:
    bool isCgiRequest() const;
	bool applyRedirectIfNeeded();
    // getters
    Cgi* useCgi();
    HttpRequest_t const& getRequest() const;
    std::string const& getResponse() const;
    std::string const& getStreamFilePath() const;
    std::streamoff getStreamFileSize() const;
    // setters
    void setStatus(int, std::string const&);
    void setBody(std::string const&, bool addLen = true);
    void addHeader(std::string const&, std::string const&);
    void buildResponse();
    // status_code 
    void setResponse(int, std::string const&, std::string const&);
    // public static functions to serve defaults
    static std::string serverError(int code, const ServerConfig* cfg, bool keepAlive, bool hasBody, const std::string& reason);
    // public ctor and dtor
    RequestHandler(HttpRequest_t const&, ServerConfig const&, const LocationConfig*, char* const*);
    RequestHandler(RequestHandler const&);
    ~RequestHandler();
};

std::ostream& operator<<(std::ostream&, RequestHandler const&);

#endif
