#pragma once
#include <SDL3/SDL.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <poll.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>

#define plat_ms SDL_GetTicks
#define SDL_mutex SDL_Mutex
static unsigned g_wake;
static int sock_wait(int s, int out, int ms){
  struct pollfd p = {s, out ? POLLOUT : POLLIN, 0};
  return poll(&p,1,ms);
}
static int sock_send(int s, const void *p, int n){return send(s,p,n,0);}
static int sock_recv(int s, void *p, int n){return recv(s,p,n,0);}
#define sock_close close
static int sock_open(uint32_t ip,int port,int timeout){
  struct sockaddr_in addr={0};
  addr.sin_family=AF_INET;
  addr.sin_port=htons(port);
  addr.sin_addr.s_addr=htonl(ip);
  int fd=socket(AF_INET,SOCK_STREAM,0);
  if(fd<0) return -1;
  int err=0;
  socklen_t len=sizeof(err);
  if(fcntl(fd,F_SETFL,O_NONBLOCK)<0 ||
    (connect(fd,(struct sockaddr*)&addr,sizeof(addr))<0 &&
    (errno!=EINPROGRESS || sock_wait(fd,1,timeout)<=0 ||
     getsockopt(fd,SOL_SOCKET,SO_ERROR,&err,&len)<0 || err)) ||
     fcntl(fd,F_SETFL,0)<0){
    close(fd);
    return -1;
  }
  return fd;
}
