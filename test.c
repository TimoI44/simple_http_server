#include <stdio.h>
#include <stdlib.h>
#include <netinet/in.h> // struct sockaddr_in, sockaddr_in6
#include <sys/socket.h>
#include <string.h>
#include <unistd.h>

int main()
{
    int sock_fd, new_socket;
    int opt = 1;
    struct sockaddr_in address;
    char buffer[1024] = {0};

    char *message = "Hello man";
    socklen_t addrlen = sizeof(address);

    address.sin_family = AF_INET;
    address.sin_port = htons(8080);
    address.sin_addr.s_addr = htonl(INADDR_ANY);

    sock_fd = socket(AF_INET, SOCK_STREAM, 0);
    setsockopt(sock_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    bind(sock_fd, (struct sockaddr *)&address, addrlen);
    listen(sock_fd, 5);
    new_socket = accept(sock_fd, (struct sockaddr *)&address, &addrlen);
    send(new_socket, message, strlen(message), 0);

    close(new_socket);
    close(sock_fd);
    return 0;
}