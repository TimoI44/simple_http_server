#include <stdio.h>
#include <stdlib.h>
#include <netinet/in.h> // struct sockaddr_in, sockaddr_in6
#include <sys/socket.h>
#include <string.h>
#include <unistd.h>

// String view allows for advanced String operations
typedef struct
{
    const char *data;
    size_t count;
} String_View;

// Function declarations
int handle_connection(int sock_fd, int buffer_size, struct sockaddr_in *address, socklen_t *addrlen);
int handle_request(String_View buffer_sv);

// convert c string to String_View
String_View sv(const char *c_string)
{
    return (String_View){
        .data = c_string,
        .count = strlen(c_string),
    };
}

// chop of amount on the right
void sv_chop_right(String_View *sv, size_t amount)
{
    if (amount > sv->count)
        amount = sv->count;
    sv->count -= amount;
}
// chop of amount on the left
void sv_chop_left(String_View *sv, size_t amount)
{
    if (amount > sv->count)
        amount = sv->count;
    sv->data += amount;
    sv->count -= amount;
}

int sv_equal_to_cstring(String_View sv, char *c_string)
{
    for (int i = 0; i < sv.count; i++)
    {
        if (*(sv.data + i) != *(c_string + i))
        {
            // return false if one character doesnt match
            return 0;
        }
    }
    return 1;
}

// chop the string by a delimeter
// the first half will be returned and the String_View will be reduced to the second half
// only the first time the delimeter appears will be detected
// the delimeter will be excluded
String_View sv_chop_by_delim(String_View *sv, char delim)
{

    size_t i = 0;
    while (i < sv->count && sv->data[i] != delim)
    {
        i += 1;
    }

    // If the delimeter was found
    if (i < sv->count)
    {
        String_View result_part = (String_View){
            .data = sv->data,
            .count = i,
        };
        sv_chop_left(sv, i + 1);
        return result_part;
    }

    // If no delimeter was found
    String_View result_part = *sv;
    sv_chop_left(sv, sv->count);
    return result_part;
}

int handle_connection(int sock_fd, int buffer_size, struct sockaddr_in *address, socklen_t *addrlen)
{
    int connection_socket;
    // buffer to store recieved data in
    char *buffer = (char *)malloc(buffer_size);
    // String_View will be needed to analyze the request
    String_View buffer_sv;

    // Accepting incoming connections and saving them in the new_socket variable
    if ((connection_socket = accept(sock_fd, address, addrlen)) < 0)
    {
        perror("Accepting connection failed");
        exit(EXIT_FAILURE);
    };

    // Recieving a new message
    recv(connection_socket, buffer, buffer_size, 0);

    buffer_sv = sv(buffer);
    handle_request(buffer_sv);

    free(buffer);
    close(connection_socket);
    return 0;
}

int handle_request(String_View buffer_sv)
{
    // getting first line, wich contains most important informations
    String_View first_line = sv_chop_by_delim(&buffer_sv, '\n');
    if (first_line.count == 0)
    {
        printf("400 Bad request");
    }
    String_View http_method = sv_chop_by_delim(&first_line, ' ');
    printf("%.*s\n", http_method.count, http_method.data);
    if (!sv_equal_to_cstring(http_method, "GET"))
    {
        printf("400 Bad request");
    }
    else
        printf("200 OK");
    return 0;
}

int main()
{
    const int BUFFER_SIZE = 1024;
    // socket descriptors
    int sock_fd;
    int opt = 1;
    // stores information like port and addresses to allow connections from
    struct sockaddr_in address;

    String_View buffer_sv;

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

    handle_connection(sock_fd, BUFFER_SIZE, &address, &addrlen);
    // Sending a message over the established connection
    // send(new_socket, message, strlen(message), 0);

    close(sock_fd);
    return 0;
}