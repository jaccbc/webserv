#ifndef WEBSERV_HPP
#define WEBSERV_HPP

#include <vector>
#include <string>
#include <iostream>
#include <unistd.h>
#include <errno.h>
#include <cstring>
#include <ctime>

#include "Config.hpp"
#include "Server.hpp"
#include "HttpRequest.hpp"
#include "RequestHandler.hpp"

#ifndef BUFFER_SIZE
#define BUFFER_SIZE  (64 * 1024) // 64Kb
#endif

class WebServ {
public:
    WebServ(char* const*);                               
    WebServ(const std::string &configPath, char* const* envp);
    WebServ(const WebServ &other);
    WebServ &operator=(const WebServ &other);
    ~WebServ();

    void run();

private:
    std::vector<ServerConfig> _configs;
    std::vector<Server>       _servers;
    char* const*              _envp;

    void initServers();
};

#endif
