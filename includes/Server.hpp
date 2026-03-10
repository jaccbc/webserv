#ifndef SERVER_HPP
#define SERVER_HPP

#include <string>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>
#include <cstring>
#include <stdexcept>
#include <iostream>
#include "Config.hpp"

class Server {
public:
    Server(const ServerConfig &config);

    const ServerConfig &getConfig() const;
    const std::string  &getHost() const;
    int                 getPort() const;

    int  getFd() const;   // socket em listen
    void initSocket();    // create socket, bind,

private:
    ServerConfig config;  // cópia da configuração deste server
    int          listenFd;
};

#endif
