#include <stdio.h>
#include <stdlib.h>
#include <netinet/in.h> // struct sockaddr_in, sockaddr_in6
#include <sys/socket.h>
#include <string.h>
#include <unistd.h>

int main()
{
    // socket descriptors
    int sock_fd, new_socket;
    int opt = 1;
    // stores information like port and addresses to allow connections from
    struct sockaddr_in address;
    // buffer to store recieved data in
    char buffer[1024] = {0};

    char *message = "Hello man";
    // size of address struct, used in the accept() function
    socklen_t addrlen = sizeof(address);

    // Configuring the address struct
    memset(&address, 0, sizeof(address));        // Set every byte to 0 to prevent possible wrong behaviour
    address.sin_family = AF_INET;                // Default socket options
    address.sin_port = htons(8080);              // Port
    address.sin_addr.s_addr = htonl(INADDR_ANY); // Accepted addresses INADDR_ANY => every address

    // Create the socket
    if ((sock_fd = socket(AF_INET, SOCK_STREAM, 0)) < 0)
    {
        perror("Socket failed");
        exit(EXIT_FAILURE);
    }
    // Socket options
    if (setsockopt(sock_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)))
    {
        perror("Setting socket options failed");
        exit(EXIT_FAILURE);
    }
    // Bind the socket to the address
    if (bind(sock_fd, (struct sockaddr *)&address, addrlen) < 0)
    {
        perror("Bind failed");
        exit(EXIT_FAILURE);
    };
    // Listen for incoming connections
    if (listen(sock_fd, 5) < 0)
    {
        perror("Listen failed");
        exit(EXIT_FAILURE);
    }
    // Accepting incoming connections and saving them in the new_socket variable
    if ((new_socket = accept(sock_fd, (struct sockaddr *)&address, &addrlen)) < 0)
    {
        perror("Accepting connection failed");
        exit(EXIT_FAILURE);
    };

    // Sending a message over the established connection
    send(new_socket, message, strlen(message), 0);

    close(new_socket);
    close(sock_fd);
    return 0;
}