/*
 * Copyright ©2025 Chris Thachuk & Naomi Alterman.  All rights reserved.
 * Permission is hereby granted to students registered for University of
 * Washington CSE 333 for use solely during Autumn Quarter 2025 for
 * purposes of the course.  No other use, copying, distribution, or
 * modification is permitted without prior written consent. Copyrights
 * for third-party components of this work must be honored.  Instructors
 * interested in reusing these course materials should contact the
 * author.
 */

#include <stdio.h>       // for snprintf()
#include <unistd.h>      // for close(), fcntl()
#include <sys/types.h>   // for socket(), getaddrinfo(), etc.
#include <sys/socket.h>  // for socket(), getaddrinfo(), etc.
#include <arpa/inet.h>   // for inet_ntop()
#include <netdb.h>       // for getaddrinfo()
#include <errno.h>       // for errno, used by strerror()
#include <string.h>      // for memset, strerror()
#include <iostream>      // for std::cerr, etc.

#include "./ServerSocket.h"

extern "C" {
  #include "libhw1/CSE333.h"
}

using std::string;

namespace hw4 {

ServerSocket::ServerSocket(uint16_t port) {
  port_ = port;
  listen_sock_fd_ = -1;
}

ServerSocket::~ServerSocket() {
  // Close the listening socket if it's not zero.  The rest of this
  // class will make sure to zero out the socket if it is closed
  // elsewhere.
  if (listen_sock_fd_ != -1)
    close(listen_sock_fd_);
  listen_sock_fd_ = -1;
}

bool ServerSocket::BindAndListen(int ai_family, int *const listen_fd) {
  // Use "getaddrinfo," "socket," "bind," and "listen" to
  // create a listening socket on port port_.  Return the
  // listening socket through the output parameter "listen_fd"
  // and set the ServerSocket data member "listen_sock_fd_"

  // STEP 1:
  struct addrinfo hints;
  struct addrinfo *results = nullptr;
  char port_str[16];

  snprintf(port_str, sizeof(port_str), "%hu", port_);

  memset(&hints, 0, sizeof(hints));
  hints.ai_family = ai_family;      // AF_INET, AF_INET6, or AF_UNSPEC
  hints.ai_socktype = SOCK_STREAM; // stream
  hints.ai_flags = AI_PASSIVE;     // use wildcard "in6addr_any" address

  int ret = getaddrinfo(nullptr, port_str, &hints, &results);
  if (ret != 0) {
    std::cerr << "getaddrinfo() failed: " << gai_strerror(ret)
              << std::endl;
    return false;
  }

  int tmp_listen_fd = -1;
  for (struct addrinfo *rp = results; rp != nullptr; rp = rp->ai_next) {
    tmp_listen_fd = socket(rp->ai_family, rp->ai_socktype, rp->ai_protocol);
    if (tmp_listen_fd == -1)
      continue;

    int opt = 1;
    setsockopt(tmp_listen_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    if (rp->ai_family == AF_INET6) {
      int v6only = 0;  // allow both v6 and v4-mapped
      setsockopt(tmp_listen_fd, IPPROTO_IPV6, IPV6_V6ONLY, &v6only,
             sizeof(v6only));
    }

    if (bind(tmp_listen_fd, rp->ai_addr, rp->ai_addrlen) == 0) {
      listen_sock_fd_ = tmp_listen_fd;
      sock_family_ = rp->ai_family;
      break;
    }

    close(tmp_listen_fd);
    tmp_listen_fd = -1;
  }

  freeaddrinfo(results);

  if (listen_sock_fd_ == -1) {
    std::cerr << "Couldn't bind to any addresses." << std::endl;
    return false;
  }

  if (listen(listen_sock_fd_, SOMAXCONN) != 0) {
    std::cerr << "listen() failed: " << strerror(errno) << std::endl;
    close(listen_sock_fd_);
    listen_sock_fd_ = -1;
    return false;
  }

  if (listen_fd != nullptr)
    *listen_fd = listen_sock_fd_;

  return true;
}

bool ServerSocket::Accept(int *const accepted_fd,
                          string *const client_addr,
                          uint16_t *const client_port,
                          string *const client_dns_name,
                          string *const server_addr,
                          string *const server_dns_name) const {
  // STEP 2:
  if (listen_sock_fd_ == -1)
    return false;

  struct sockaddr_storage peer_addr;
  socklen_t peer_len = sizeof(peer_addr);
  int afd = accept(listen_sock_fd_, (struct sockaddr *)&peer_addr, &peer_len);
  if (afd == -1) {
    std::cerr << "accept() failed: " << strerror(errno) << std::endl;
    return false;
  }

  *accepted_fd = afd;

  char hostbuf[INET6_ADDRSTRLEN];
  char servbuf[NI_MAXSERV];
  if (getnameinfo((struct sockaddr *)&peer_addr, peer_len,
                  hostbuf, sizeof(hostbuf), servbuf, sizeof(servbuf),
                  NI_NUMERICHOST | NI_NUMERICSERV) != 0) {
    close(afd);
    return false;
  }
  *client_addr = hostbuf;
  *client_port = static_cast<uint16_t>(atoi(servbuf));

  char named_host[NI_MAXHOST];
  if (getnameinfo((struct sockaddr *)&peer_addr, peer_len,
                  named_host, sizeof(named_host), nullptr, 0, 0) == 0) {
    *client_dns_name = named_host;
  } else {
    *client_dns_name = *client_addr;
  }

  struct sockaddr_storage local_addr;
  socklen_t local_len = sizeof(local_addr);
  if (getsockname(afd, (struct sockaddr *)&local_addr, &local_len) != 0) {
    close(afd);
    return false;
  }
  char localbuf[INET6_ADDRSTRLEN];
  if (getnameinfo((struct sockaddr *)&local_addr, local_len,
                  localbuf, sizeof(localbuf), nullptr, 0,
                  NI_NUMERICHOST) != 0) {
    close(afd);
    return false;
  }
  *server_addr = localbuf;

  if (getnameinfo((struct sockaddr *)&local_addr, local_len,
                  named_host, sizeof(named_host), nullptr, 0, 0) == 0) {
    *server_dns_name = named_host;
  } else {
    *server_dns_name = *server_addr;
  }

  return true;
}

}  // namespace hw4
