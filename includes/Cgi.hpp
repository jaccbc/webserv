/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Cgi.hpp                                            :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: joandre- <joandre-@student.42lisboa.com>   +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/01/21 11:11:33 by joandre-          #+#    #+#             */
/*   Updated: 2026/03/10 00:57:54 by joandre-         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#ifndef CGI_HPP
# define CGI_HPP

#include <unistd.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <limits.h>
#include <fcntl.h>
#include <cstdlib>
#include <cstring>
#include <string>
#include <map>
#include <vector>
#include "HttpRequest.hpp"

class RequestHandler;
struct ServerConfig;
struct LocationConfig;

enum CgiState {
  NONE = 0,
  FAILED,     //1
  CREATED,    //2
  RUNNING,    //3
  FINISHED    //4
};

class Cgi {
  private:
    std::string ext;
    std::string scriptPath;
    std::string cgiPath;
    std::string interpreter;
    std::string inFilename;
    std::string outFilename;
    std::string output;
    std::streampos bodyOffset;
    std::streamoff bodySize;
    int fdIn;
    int fdOut;
    // cgi environmnet variables
    std::string system_path;
    std::string content_length;
    std::string content_type;
    std::string gateway_interface;
    std::string path_info;
    std::string path_translated;
    std::string query_string;
    std::string remote_addr;
    std::string remote_host;
    std::string request_method;
    std::string script_name;
    std::string server_name;
    std::string server_port;
    std::string server_protocol;
    std::string server_software;
    std::string special_x_header;
    CgiState state;
    pid_t childPid;
    int exitStatus;
    void envBuilder(char* const*, HttpRequest_t const&, ServerConfig const&);
  public:
    bool set();
    bool start();
    bool readCgiOutput();
    bool hasFinished();
    void prepareResponse(RequestHandler&);
    std::streampos getBodyOffset() const;
    std::streamoff getBodySize() const;
    std::string const& getOutFilename() const;
    CgiState getState();
    void setState(CgiState);
    void setRemoteHost(std::string const&);
    Cgi(std::string const&, char* const*, HttpRequest_t const&, ServerConfig const&, const LocationConfig*);
    ~Cgi();
};

#endif
