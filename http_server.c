#include <stdio.h>
#include <stdlib.h>
#include <netinet/in.h> // struct sockaddr_in, sockaddr_in6
#include <sys/socket.h>
#include <sys/stat.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>

#define BUFFER_SIZE 1024
#define PORT 8080

// String view allows for advanced String operations
typedef struct
{
    const char *data;
    size_t count;
} String_View;

// Function declarations
int handle_connection(int sock_fd, struct sockaddr_in *address, socklen_t *addrlen);
int handle_request(String_View buffer_sv);
int create_http_response(char *, size_t *, char *, char *);

const char *get_mime_type(const char *file_ext)
{
    if (strcasecmp(file_ext, "html") == 0 || strcasecmp(file_ext, "htm") == 0)
    {
        return "text/html";
    }
    else if (strcasecmp(file_ext, "txt") == 0)
    {
        return "text/plain";
    }
    else if (strcasecmp(file_ext, "jpg") == 0 || strcasecmp(file_ext, "jpeg") == 0)
    {
        return "image/jpeg";
    }
    else if (strcasecmp(file_ext, "png") == 0)
    {
        return "image/png";
    }
    else
    {
        return "application/octet-stream";
    }
}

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

int handle_connection(int sock_fd, struct sockaddr_in *address, socklen_t *addrlen)
{
    int connection_socket;
    // buffer to store recieved data in
    char *buffer = (char *)malloc(BUFFER_SIZE);
    char *response_buffer = (char *)malloc(BUFFER_SIZE * sizeof(char));
    size_t response_len;
    // String_View will be needed to analyze the request
    String_View buffer_sv;

    // Accepting incoming connections and saving them in the new_socket variable
    if ((connection_socket = accept(sock_fd, address, addrlen)) < 0)
    {
        perror("Accepting connection failed");
        exit(EXIT_FAILURE);
    };

    // Recieving a new message
    if ((recv(connection_socket, buffer, BUFFER_SIZE, 0)) < 0)
    {
        perror("Recieving failed");
        exit(EXIT_FAILURE);
    };

    // buffer_sv = sv(buffer);
    // handle_request(buffer_sv);

    create_http_response(response_buffer, &response_len, "./index.html", "html");
    send(connection_socket, response_buffer, response_len, 0);

    free(buffer);
    close(connection_socket);
    return 0;
}

int create_http_response(char *response_buffer, size_t *response_len, char *file_name, char *file_ext)
{

    const char *mime_type = get_mime_type(file_ext);

    int file_fd = open(file_name, O_RDONLY);
    // If the file is not found
    if (file_fd == -1)
    {
        snprintf(response_buffer, BUFFER_SIZE,
                 "HTTP/1.1 404 Not Found\r\n"
                 "Content-Type: text/plain\r\n"
                 "\r\n"
                 "404 Not Found");
        *response_len = strlen(response_buffer);
        return -1;
    }

    // get the file size
    struct stat file_stat;
    fstat(file_fd, &file_stat);
    off_t file_size = file_stat.st_size;

    char *header = (char *)malloc(BUFFER_SIZE * sizeof(char));
    snprintf(header, BUFFER_SIZE,
             "HTTP/1.1 200 OK\r\n"
             "Content-Type: %s\r\n"
             "\r\n",
             mime_type);

    // copy the header to the response
    *response_len = 0;
    memcpy(response_buffer, header, strlen(header));
    *response_len += strlen(header);

    // copy file to response
    ssize_t bytes_read;
    while ((bytes_read = read(file_fd, response_buffer + *response_len, BUFFER_SIZE - *response_len)) > 0)
    {
        *response_len += bytes_read;
    }

    free(header);
    close(file_fd);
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
    address.sin_port = htons(PORT);              // Port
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

    handle_connection(sock_fd, &address, &addrlen);
    // Sending a message over the established connection
    // send(new_socket, message, strlen(message), 0);

    close(sock_fd);
    return 0;
}