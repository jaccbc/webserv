/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Cgi.cpp                                            :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: vamachad <vamachad@student.42lisboa.com    +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/01/21 12:18:47 by joandre-          #+#    #+#             */
/*   Updated: 2026/02/16 02:22:14 by vamachad         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "../includes/Cgi.hpp"
#include "../includes/RequestHandler.hpp"
#include <iostream> // debug

CgiState Cgi::getState() { return state; }

void Cgi::setState(CgiState newState) { state = newState; }

void Cgi::setRemoteHost(std::string const& addr) {
  remote_addr += addr;
  remote_host += addr;
}

std::streampos Cgi::getBodyOffset() const { return bodyOffset; }

std::streamoff Cgi::getBodySize() const { return bodySize; }

std::string const& Cgi::getOutFilename() const { return outFilename; }

// forks a process to execute a script
bool Cgi::start() {
  if (state != CREATED) return false;
  if ((childPid = ::fork()) == -1) {
    ::close(fdIn);
    ::close(fdOut);
    fdIn = fdOut = -1;
    state = FAILED;
    std::cerr << "[ERROR] " << strerror(errno) << std::endl;
    return false;
  }
  if (childPid == 0) {
    if (::dup2(fdIn, STDIN_FILENO) == -1 || ::dup2(fdOut, STDOUT_FILENO) == -1) {
      ::close(fdIn);
      ::close(fdOut);
      fdIn = fdOut = -1;
      std::cerr << "[ERROR] " << strerror(errno) << std::endl;
      exit(EXIT_FAILURE);
    }
    std::string::size_type pos = scriptPath.find('?');
    if (pos != std::string::npos)
      scriptPath = scriptPath.substr(0, pos);
    // child goes to the script folder path to run it
    pos = scriptPath.rfind("/");
    std::string dir = scriptPath.substr(0, pos);
    if (::chdir(dir.c_str()))
      exit(EXIT_FAILURE);
    scriptPath.erase(0, pos+1); // +1 for the "/"
    char* const argv[] = {
      const_cast<char*>(cgiPath.c_str()),
      const_cast<char*>(scriptPath.c_str()),
      NULL
    };
    // array of cgi environment variables
    char* const envp[] = {
      const_cast<char*>(system_path.c_str()),
      const_cast<char*>(content_length.c_str()),
      const_cast<char*>(content_type.c_str()),
      const_cast<char*>(gateway_interface.c_str()),
      const_cast<char*>(path_info.c_str()),
      const_cast<char*>(path_translated.c_str()),
      const_cast<char*>(query_string.c_str()),
      const_cast<char*>(remote_addr.c_str()),
      const_cast<char*>(remote_host.c_str()),
      const_cast<char*>(request_method.c_str()),
      const_cast<char*>(server_name.c_str()),
      const_cast<char*>(server_port.c_str()),
      const_cast<char*>(server_protocol.c_str()),
      const_cast<char*>(server_software.c_str()),
      const_cast<char*>(special_x_header.c_str()),
      NULL
    }; 
    execve(argv[0] , argv, envp);
    std::cerr << "[ERROR] " << strerror(errno) << std::endl;
    exit(EXIT_FAILURE);
  }
  ::close(fdIn);
  ::close(fdOut);
  state = RUNNING;
  return true;
}

// open 2 disk files to perform I/O operations
bool Cgi::set() {
  if (state != NONE) return false;
  fdIn = ::open(inFilename.c_str(), O_RDONLY);
  if (fdIn == -1) {
    std ::cerr << "[ERROR] CGI failed to open: " << inFilename << std::endl;
    state = FAILED;
    return false;
  }
  fdOut = ::open(outFilename.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
  if (fdOut == -1) {
    std ::cerr << "[ERROR] CGI failed to open: " << outFilename << std::endl;
    ::close(fdIn);
    state = FAILED;
    return false;
  }
  state = CREATED;
  return true;
}

// reads the cgi stdout
bool Cgi::readCgiOutput() {
  std::ifstream in(outFilename.c_str(), std::ios::binary);
  if (!in.is_open()) {
    state = FAILED;
    return false;
  }
  output.clear();
  char c = 0;
  while (in.get(c)) {
    output += c;
    std::string::size_type len = output.size();
    if (len >= 4 && output.compare(len - 4, 4, "\r\n\r\n") == 0)
      break;
    if (len > RL_MAX)
      break; 
  }
  bodyOffset = in.tellg();
  if (bodyOffset == static_cast<std::streampos>(-1)) {
    bodyOffset = output.size();
  }
  in.clear();
  in.seekg(0, std::ios::end);
  bodySize = in.tellg() - static_cast<std::streamoff>(bodyOffset);
  in.close();
  state = FINISHED;
  return true;
}

// check if cgi child have finished execution
bool Cgi::hasFinished() {
  pid_t r = ::waitpid(childPid, &exitStatus, WNOHANG);
  if (r == 0) return false;
  else if (r == childPid) {
    state = FINISHED;
    return true;
  }
  state = FAILED;
  return true;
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

// build the cgi response
void Cgi::prepareResponse(RequestHandler& handler) {
  handler.setStatus(200, "OK");
  // parse headers from output
  std::istringstream cgiStream(output);
  std::string line;
  while (getline(cgiStream, line)) {
    // remove trailing \r if present
    if (!line.empty() && line[line.size() - 1] == '\r') {
      line.erase(line.size() - 1);
    }
    if (line.empty()) break;
    std::string::size_type pos = line.find(":");
    if (pos != std::string::npos) {
      std::string name, value;
      name = line.substr(0, pos);
      value = line.substr(pos+1);
      trimmer(name); trimmer(value);
      if (name == "Status") {
        std::istringstream codeStream(value);
        int code = 0;
        codeStream >> code;
        pos = value.find(" ");
        if (pos != std::string::npos)
          value = value.substr(pos+1);
        handler.setStatus(code, value);
        continue;
      }
      handler.addHeader(name, value);
    }
  }
  output.clear();
  std::ostringstream cl;
  cl << bodySize;
  handler.addHeader("Content-Length", cl.str());
  handler.addHeader("Connection", handler.getRequest().connect ? "keep-alive" : "close");
  handler.buildResponse();
}

// helper function to create environment variables for CGI
void Cgi::envBuilder(char* const* envp, HttpRequest_t const& request, ServerConfig const& srvCfg) {
  // PATH variable from the system environment
  for (std::size_t i = 0; envp[i]; i++) {
    if (std::strncmp(envp[i], "PATH=", std::strlen("PATH=")) == 0) {
      system_path = envp[i];
    }
  }
  // CONTENT_LENGTH
  if (!request.bodyFile.empty()) {
    struct stat st;
    if (::stat(request.bodyFile.c_str(), &st) == -1) {
      content_length += "0";
    }
    else {
      std::ostringstream len;
      len << st.st_size;
      content_length += len.str();
    }
  }
  else {
    content_length += "0";
  }
  std::string s = srvCfg.root;
  std::string::size_type pos = s.find("./");
  if (pos != std::string::npos) {
    char path[PATH_MAX+1] = {0};
    if (::getcwd(path, PATH_MAX) == NULL)
      throw std::runtime_error(strerror(errno));
    s = path + s.substr(pos+std::strlen("."));
  }
  s = request.httpVersion;
  std::transform(s.begin(), s.end(), s.begin(), static_cast<int(*)(int)>(std::toupper));
  server_protocol += s;
  std::stringstream port;
  port << srvCfg.port;
  server_port += port.str();
  request_method += HttpParser::getMethodName(request.method);
  if (request.method == POST) {
    std::multimap<std::string,std::string>::const_iterator it = request.headers.find("content-type");
    if (it != request.headers.end())
        content_type += it->second;
  }
  // SCRIPT_NAME must be URL-based (what the client requested), not filesystem path.
  std::string::size_type queryPos = request.uri.find('?');
  std::string pathOnly = (queryPos == std::string::npos)
    ? request.uri
    : request.uri.substr(0, queryPos);
  std::string scriptNameUrl = pathOnly;
  std::string::size_type extPos = pathOnly.find(ext);
  if (extPos != std::string::npos)
    scriptNameUrl = pathOnly.substr(0, extPos + ext.size());
  if (scriptNameUrl.empty())
    scriptNameUrl = "/";
  script_name += scriptNameUrl;
  // gets server name from host header
  server_name += srvCfg.host;
  pos = pathOnly.find(".");
  s = pos == std::string::npos ? pathOnly : pathOnly.substr(pos);
  pos = s.find("/");
  if (pos != std::string::npos) s = s.substr(pos);
  if (s[0] == '.') s = "/";
  path_info += s;
  if (queryPos != std::string::npos)
    query_string += request.uri.substr(queryPos + 1);
  // add environment variables headers with HTTP_ prefix
  std::multimap<std::string, std::string>::const_iterator it = request.headers.begin();
  while (it != request.headers.end()) {
    if (it->first.size() >= 2 && it->first.compare(0, 2, "x-") == 0) {
      std::string key = it->first;
  	  for (std::size_t i = 0; i < key.size(); ++i) {
    	  if (key[i] == '-')
      		  key[i] = '_';
    	  else
      		  key[i] = static_cast<char>(std::toupper(key[i]));
      }
      special_x_header = "HTTP_" + key;
      special_x_header += "=" + it->second;
      break;
    }
    ++it;
  }
}

// default ctor
Cgi::Cgi(std::string const& path, char* const* envp, HttpRequest_t const& request, ServerConfig const& srvCfg, const LocationConfig* loc)
  : scriptPath(path),
    inFilename(request.bodyFile),
    outFilename(request.bodyFile + "_out"),
    bodyOffset(0),
    bodySize(0),
    fdIn(-1),
    fdOut(-1),
    content_length("CONTENT_LENGTH="),
    content_type("CONTENT_TYPE="),
    gateway_interface("GATEWAY_INTERFACE=CGI/1.1"),
    path_info("PATH_INFO="),
    path_translated("PATH_TRANSLATED="),
    query_string("QUERY_STRING="),
    remote_addr("REMOTE_ADDR="),
    remote_host("REMOTE_HOST="),
    request_method("REQUEST_METHOD="),
    script_name("SCRIPT_NAME="),
    server_name("SERVER_NAME="),
    server_port("SERVER_PORT="),
    server_protocol("SERVER_PROTOCOL="),
    special_x_header(""),
    state(NONE),
    exitStatus(-1) {
  if (!envp) {
    state = FAILED;
    return;
  }
  childPid = -1;
  std::string::size_type dot = scriptPath.rfind('.');
  ext = dot != std::string::npos ? scriptPath.substr(dot) : scriptPath;
  std::string::size_type pos = ext.find('?');
  ext = ext.substr(0, pos);
  if (loc) {
    for (std::size_t i = 0; i < loc->cgi_ext.size(); i++) {
      if (ext == loc->cgi_ext[i]) {
        if (i < loc->cgi_path.size()) {
          cgiPath = loc->cgi_path[i];
        }
      }
    }
  }
  envBuilder(envp, request, srvCfg);
}

// object dtor
Cgi::~Cgi() {
  if (state == RUNNING) {
    ::kill(childPid, SIGTERM);
    ::waitpid(childPid, &exitStatus, 0);
  }
  std::remove(outFilename.c_str());
}