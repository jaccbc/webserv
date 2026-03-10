/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   WebServ.cpp                                        :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: vamachad <vamachad@student.42lisboa.com    +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2025/11/14 22:39:23 by tgrunho-          #+#    #+#             */
/*   Updated: 2026/02/10 15:10:24 by vamachad         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "../includes/Webserv.hpp"
#include "../includes/Cgi.hpp"
#include <iostream>
#include <poll.h>
#include <set>
#include <csignal>

// =============================
//     Signals (graceful stop)
// =============================

static volatile sig_atomic_t g_stop = 0;

static void handleStopSignal(int /*sig*/)
{
    g_stop = 1;
}

static void installSignalHandlers()
{
    std::signal(SIGINT, handleStopSignal);   // Ctrl+C
    std::signal(SIGTERM, handleStopSignal);  // kill <pid>
    std::signal(SIGQUIT, handleStopSignal);  // Ctrl+'\'
    std::signal(SIGPIPE, SIG_IGN);           // don't die on write() to closed socket
}

// =============================
//     Canonical Form
// =============================

WebServ::WebServ(char* const* envp)
    : _configs(), _servers(), _envp(envp)
{
}

WebServ::WebServ(const std::string &configPath, char* const* envp)
    : _configs(), _servers(), _envp(envp)
{
    _configs = Config::parseFile(configPath);
    initServers();
}

WebServ::WebServ(const WebServ &other)
    : _configs(other._configs), _servers(other._servers)
{
}

WebServ &WebServ::operator=(const WebServ &other)
{
    if (this != &other) {
        _configs  = other._configs;
        _servers  = other._servers;
    }
    return *this;
}

/*
  Object destructor
*/
WebServ::~WebServ() {}

// =============================
//     Private Methods
// =============================

void WebServ::initServers() {
    _servers.clear();
    for (std::vector<ServerConfig>::const_iterator it = _configs.begin();
         it != _configs.end(); ++it) {
        _servers.push_back(Server(*it));
    }
}

// =============================
//        Poll helpers
// =============================

struct ClientState {
    HttpRequest_t   req;
    std::string     inBuffer;
    std::string     outBuffer;
    std::ifstream*   bodyStream;
    std::streamoff  remainBytes;
    std::string     client_addr;
    time_t          deadline;   // timeout absoluto
    bool            writing;    // false = ler, true = escrever
    int             srvIndex; // which ServerConfig this index belongs to
    RequestHandler* handler;
    bool            keepAlive;

    ClientState()
      : inBuffer(),
        outBuffer(),
        bodyStream(NULL),
        remainBytes(0),
        client_addr(),
        deadline(0), 
        writing(false), 
        srvIndex(-1),
        handler(NULL),
        keepAlive(false) {
        inBuffer.reserve(BUFFER_SIZE+1);
        }
};

static void setNonBlocking(int fd)
{
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags < 0) return;
    fcntl(fd, F_SETFL, flags | O_NONBLOCK);
}

static bool isListenFd(const std::vector<Server> &servers, int fd)
{
    for (std::vector<Server>::const_iterator it = servers.begin();
         it != servers.end(); ++it) {
        if (it->getFd() == fd) return true;
    }
    return false;
}

// Normal client FD: delete handler (if any), close, and remove from poll list
static void closeClient(std::vector<pollfd> &pfds, std::map<int, ClientState> &clients, size_t &i) {
  int fd = pfds[i].fd;
  std::map<int, ClientState>::iterator itc = clients.find(fd);
  if (itc != clients.end()) {
    itc->second.req.remove();
    delete itc->second.handler;
    itc->second.handler = NULL;
    delete itc->second.bodyStream;
    itc->second.bodyStream = NULL;
  }
  close(fd);
  clients.erase(fd);
  pfds.erase(pfds.begin() + i);
  if (i > 0) --i;
  else i = static_cast<std::size_t>(-1);
}

static void setClientPollin(std::vector<pollfd> &pfds, size_t i) {
    pfds[i].events = POLLIN;
}

static void setClientPollout(std::vector<pollfd> &pfds, size_t i) {
    pfds[i].events = POLLOUT;
}

// =============================
//         Methods
// =============================

void WebServ::run() {
  installSignalHandlers();
  std::cout << "WebServ starting with " << _configs.size()
            << " configured servers" << std::endl;
  debugPrintServers(_configs);
  for (std::vector<Server>::iterator it = _servers.begin();
    it != _servers.end(); ++it) {
    it->initSocket();
  }
  std::cout << "Sockets created and now listening.\n";
  std::vector<pollfd> pfds;
  std::map<int, ClientState> clients;
  for (std::vector<Server>::iterator it = _servers.begin();
    it != _servers.end(); ++it) {
    int lfd = it->getFd();
    setNonBlocking(lfd);
    pollfd p;
    p.fd = lfd;
    p.events = POLLIN;
    p.revents = 0;
    pfds.push_back(p);
  }
  std::cout << "[poll] started\n";
  const int POLL_TIMEOUT_MS  = 1000;
  const int CLIENT_TIMEOUT_S = 100;

  while (g_stop != 1) {
    int ret = poll(&pfds[0], pfds.size(), POLL_TIMEOUT_MS);
    if (ret < 0) {
      std::cerr << "[poll] " << strerror(errno) << std::endl;
      break;
    }
    time_t now = std::time(NULL);
    // =============================
    // Timeout sweep (só clientes)
    // =============================
    for (size_t k = 0; k < pfds.size(); ++k) {
      int fd = pfds[k].fd;
      if (isListenFd(_servers, fd))
        continue;
      std::map<int, ClientState>::iterator itc = clients.find(fd);
      if (itc != clients.end() && itc->second.deadline != 0 && now > itc->second.deadline) {
        // generates 408 request timeout
        itc->second.outBuffer.assign(RequestHandler::serverError(408, &_configs[itc->second.srvIndex], false, true, "Request Timeout"));
        itc->second.writing = true;
        itc->second.keepAlive = false;
        setClientPollout(pfds, k);
        itc->second.req.remove();
        delete itc->second.handler;
        itc->second.handler = NULL;
        delete itc->second.bodyStream;
        itc->second.bodyStream = NULL;
      }
    }
    // =============================
    // CHECK CGI STATUS
    // =============================
    for (size_t i = 0; i < pfds.size(); ++i) {
      int fd = pfds[i].fd;
      if (isListenFd(_servers, fd)) continue;
      ClientState &st = clients[fd];
      if (st.handler && st.handler->useCgi()) {
        Cgi *cgi = st.handler->useCgi();
        if (cgi->getState() == RUNNING && cgi->hasFinished()) {
          if (cgi->readCgiOutput()) {
            cgi->prepareResponse(*st.handler);
            st.outBuffer.assign(st.handler->getResponse());
            st.bodyStream = new std::ifstream(cgi->getOutFilename().c_str(), std::ios::in | std::ios::binary);
            st.bodyStream->seekg(cgi->getBodyOffset());
            st.remainBytes = cgi->getBodySize();
            st.writing = true;
            st.req.reset();
            setClientPollout(pfds, i);
            st.deadline = now + CLIENT_TIMEOUT_S;
          }
          else {
            st.outBuffer.assign(RequestHandler::serverError(500, &_configs[st.srvIndex], false, true, "CGI Read Failed"));
            st.writing = true;
            st.req.reset();
            setClientPollout(pfds, i);
          }
          continue;
        }
      }
    }
    for (size_t i = 0; i < pfds.size(); ++i) {
      int fd = pfds[i].fd;
      bool hasPipelinedData = false;
      if (!isListenFd(_servers, fd) && clients.count(fd)) {
        ClientState &st = clients[fd];
        hasPipelinedData = (!st.inBuffer.empty() && st.handler == NULL && !st.writing);
      }
      if (pfds[i].revents == 0 && !hasPipelinedData) continue;
      // =============================
      // LISTEN FD -> ACCEPT
      // =============================
      if (isListenFd(_servers, fd) && (pfds[i].revents & POLLIN)) {
        while (true) {
          struct sockaddr clientAddr;
          socklen_t len = sizeof(clientAddr);
          int cfd = accept(fd, &clientAddr, &len);
          if (cfd < 0) break;
          struct sockaddr_in* s = reinterpret_cast<struct sockaddr_in*>(&clientAddr);
          unsigned char* byte = reinterpret_cast<unsigned char*>(&s->sin_addr.s_addr);
          std::ostringstream addr;
          addr << static_cast<int>(byte[0]) << "."
              << static_cast<int>(byte[1]) << "."
              << static_cast<int>(byte[2]) << "."
              << static_cast<int>(byte[3]);
          setNonBlocking(cfd);
          pollfd cp;
          cp.fd = cfd;
          cp.events = POLLIN;
          cp.revents = 0;
          pfds.push_back(cp);
          ClientState& st = clients[cfd];
          st.client_addr = addr.str();
          st.deadline = now + CLIENT_TIMEOUT_S;
          st.writing = false;
          // assings the current server index to the ClientState struct for later reference
          for (std::size_t a = 0; a < _servers.size(); ++a) {
            if (_servers[a].getFd() == fd) {
              st.srvIndex = a; break;
            }
          }
        }
        continue;
      }
      // =============================
      // CLIENT FD -> READ
      // =============================
      bool canRead = (pfds[i].revents & POLLIN);
      if (!isListenFd(_servers, fd) && (canRead || hasPipelinedData)) {
        // NORMAL HTTP READ
        if (canRead) {
          std::vector<char> buffer(BUFFER_SIZE);
          ssize_t r = read(fd, &buffer[0], BUFFER_SIZE);
          if (r <= 0) {
            closeClient(pfds, clients, i);
            continue;
          }
          clients[fd].inBuffer.append(&buffer[0], r);
        }
        ClientState &st = clients[fd];
        st.deadline = now + CLIENT_TIMEOUT_S;
        if (!st.req.cfg) st.req.cfg = &_configs[st.srvIndex];
        if (st.handler == NULL) {
          try {
            HttpParser::parse(st.req, st.inBuffer);
            st.keepAlive = st.req.connect;
            if (clients[fd].srvIndex == -1)
              throw std::runtime_error("Server index not found");
          }
          catch (const HttpError& e) {
            std::cerr << "[ERROR] " << e.what() << std::endl;
            const ServerConfig* cfg = NULL;
            if (st.srvIndex >= 0)
              cfg = &_configs[st.srvIndex];
            st.outBuffer.assign(RequestHandler::serverError(e.status(), cfg, false, true, e.what()));
            st.writing = true;
            setClientPollout(pfds, i);
            st.req.reset();
            continue;
          }
          catch (const std::exception& e) {
            std::cerr << "[ERROR] " << e.what() << std::endl;
            const ServerConfig* cfg = NULL;
            if (st.srvIndex >= 0)
              cfg = &_configs[st.srvIndex];
            std::string resp(RequestHandler::serverError(500, cfg, false, true, "Internal Server Error"));
            st.outBuffer.assign(resp);
            st.writing = true;
            setClientPollout(pfds, i);
            st.req.reset();
            continue;
          }
          if (!st.req.completeParse) {
            if (st.req.reqlineParsed && st.req.headerParsed) {
              st.deadline = now + CLIENT_TIMEOUT_S;
            }
            setClientPollin(pfds, i);
            continue;
          }
        }
        try {
          const LocationConfig* loc = findLocation(_configs[st.srvIndex], st.req.uri);
          if (!st.handler) st.handler = new RequestHandler(st.req, _configs[st.srvIndex], loc, _envp);
          if (st.handler && st.handler->useCgi()) {
            Cgi *cgi = st.handler->useCgi();
            if (cgi->getState() == CREATED) {
              cgi->setRemoteHost(st.client_addr);
              cgi->start();
            }
            if (cgi->getState() == FAILED) {
              if (_envp == NULL)
                throw std::runtime_error("CGI did not receive PATH variable from the system");
              throw std::runtime_error(strerror(errno));
            }
            continue;
          }
          st.outBuffer.assign(st.handler->getResponse());
          st.writing = true;
          if (!st.handler->getStreamFilePath().empty()) {
            if (st.bodyStream) {
              st.bodyStream->close();
              delete st.bodyStream;
              st.bodyStream = NULL;
            }
            st.bodyStream = new std::ifstream(st.handler->getStreamFilePath().c_str(), std::ios::in | std::ios::binary);
            st.remainBytes = st.handler->getStreamFileSize();
          }
          st.req.reset();
          setClientPollout(pfds, i);
          st.deadline = now + CLIENT_TIMEOUT_S;
          continue;
        }
        catch (std::exception const& e) {
          std::cerr << "[ERROR] " << e.what() << std::endl;
          const ServerConfig* cfg = &_configs[st.srvIndex];
          st.outBuffer.assign(RequestHandler::serverError(500, cfg, false, true, e.what()));
          st.writing = true;
          st.req.reset();
          setClientPollout(pfds, i);
          st.deadline = now + CLIENT_TIMEOUT_S;
          continue;
        }
      }
      // =============================
      // CLIENT FD -> WRITE
      // =============================
      if (!isListenFd(_servers, fd) && (pfds[i].revents & POLLOUT)) {
        ClientState &st = clients[fd];
        st.deadline = now + CLIENT_TIMEOUT_S;
        if (!st.outBuffer.empty()) {
          ssize_t w = write(fd, st.outBuffer.data(), st.outBuffer.size());
          if (w <= 0) {
            closeClient(pfds, clients, i);
            continue;
          }
          st.outBuffer.erase(0, w);
        }
        else if (st.bodyStream && st.bodyStream->is_open() && st.remainBytes > 0) {
          std::vector<char> buffer(BUFFER_SIZE);
          std::streamsize byteLen = (st.remainBytes < BUFFER_SIZE) ? st.remainBytes : BUFFER_SIZE;
          st.bodyStream->read(&buffer[0], byteLen);
          std::streamsize byteRead = st.bodyStream->gcount();
          if (byteRead > 0) { 
            ssize_t w = write(fd, &buffer[0], byteRead);
            if (w == 0) {
              closeClient(pfds, clients, i);
              continue;
            }
            if (w < 0) {
              // on failure move the offset back
              st.bodyStream->clear();
              st.bodyStream->seekg(-byteRead, std::ios::cur);
              continue;
            }
            if (w < byteRead) {
              st.bodyStream->clear();
              // on partial writes move the offset to the unwritten portion
              st.bodyStream->seekg(w - byteRead, std::ios::cur);
            }
            st.remainBytes -= w;
          }
          if (st.remainBytes <= 0) {
            st.bodyStream->close();
            delete st.bodyStream;
            st.bodyStream = NULL;
          }
        }
        else {
          if (st.bodyStream) {
            if (st.bodyStream->is_open())
              st.bodyStream->close();
            delete st.bodyStream;
            st.bodyStream = NULL;
          }
          delete st.handler;
          st.handler = NULL;
          if (st.keepAlive) {
            st.writing = false;
            st.keepAlive = false;
            st.req.reset();
            st.deadline = now + CLIENT_TIMEOUT_S;
            setClientPollin(pfds, i); 
          }
          else {
            closeClient(pfds, clients, i);
          }
        }
      }
    }
  } // end of main while loop
  // =============================
  // Graceful shutdown / cleanup
  // =============================
  // Close every FD still registered in poll
  for (size_t i = 0; i < pfds.size(); ++i) {
    if (pfds[i].fd >= 0) {
      ::close(pfds[i].fd);
    }
  }
  // Delete RequestHandlers (may own CGI objects/resources)
  for (std::map<int, ClientState>::iterator it = clients.begin();
    it != clients.end(); ++it) {
    it->second.req.remove();
    delete it->second.handler;
    if (it->second.bodyStream) {
      it->second.bodyStream->close();
      delete it->second.bodyStream;
    }
  }
  clients.clear();
  pfds.clear();
  std::cout << "[poll] stopped cleanly" << std::endl;
}