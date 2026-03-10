/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Server.cpp                                         :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: tgrunho- <tgrunho-@student.42.fr>>         +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2025/12/09 22:33:07 by tgrunho-          #+#    #+#             */
/*   Updated: 2025/12/10 23:39:50 by tgrunho-         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "../includes/Server.hpp"

Server::Server(const ServerConfig &cfg)
: config(cfg), listenFd(-1) {
}

const ServerConfig &Server::getConfig() const {
    return config;
}

const std::string &Server::getHost() const {
    return config.host;
}

int Server::getPort() const {
    return config.port;
}

int Server::getFd() const {
    return listenFd;
}

void Server::initSocket() {
    // create TCP IPv4 socket
    listenFd = socket(AF_INET, SOCK_STREAM, 0);
    if (listenFd < 0) {
        throw std::runtime_error("socket() failed");
    }

    //Allow port reuse
    int opt = 1;
    if (setsockopt(listenFd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        close(listenFd);
        throw std::runtime_error("setsockopt(SO_REUSEADDR) failed");
    }

    // Prepare address structure
    struct sockaddr_in addr;
    std::memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(config.port);

    if (config.host.empty() || config.host == "0.0.0.0") {
        addr.sin_addr.s_addr = INADDR_ANY;
    } else {
        if (inet_pton(AF_INET, config.host.c_str(), &addr.sin_addr) <= 0) {
            close(listenFd);
            throw std::runtime_error("inet_pton() failed for host: " + config.host);
        }
    }

    // Bind socket to address
    if (bind(listenFd, reinterpret_cast<struct sockaddr*>(&addr), sizeof(addr)) < 0) {
        close(listenFd);
        throw std::runtime_error("bind() failed");
    }

    // Start listening
    if (listen(listenFd, 128) < 0) {
        close(listenFd);
        throw std::runtime_error("listen() failed");
    }

    // Set socket as non-blocking
    int flags = fcntl(listenFd, F_GETFL, 0);
    if (flags < 0) {
        close(listenFd);
        throw std::runtime_error("fcntl(F_GETFL) failed");
    }

    if (fcntl(listenFd, F_SETFL, flags | O_NONBLOCK) < 0) {
        close(listenFd);
        throw std::runtime_error("fcntl(F_SETFL) failed (O_NONBLOCK)");
    }

    std::cout << "[Server] Listening on " 
              << getHost() << ":" << getPort() << std::endl;
}
