//@author Timo Ihbe
#include <stdio.h>
#include <stdlib.h>
#include <netinet/in.h> // struct sockaddr_in, sockaddr_in6
#include <sys/socket.h>
#include <sys/stat.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <fcntl.h>

// TODOs
//  - String View in andere datei aufräumen
//  - Error handling verbessern
//  - C best practises

// Size used for buffers in bytes
#define BUFFER_SIZE 1024
// Amount of characters that should be allocated for the file path
#define MAX_FILE_PATH_LENGTH 256
#define PORT 8080

// Addresses of error files
#define ERRORPATH_400 "./error/400.html"
#define ERRORPATH_404 "./error/404.html"

// String view allows for advanced String operations
typedef struct
{
    const char *data;
    size_t count;
} String_View;

// Stores important information about the request send to the server
typedef struct
{
    String_View http_method;
    String_View file_path;
    String_View http_version;
} Http_Request;

// Function declarations
int handle_connection(void *arg);
Http_Request handle_request(char *buffer);
Http_Request generate_bad_request();
void create_http_response(char *response_buffer, char *file_name, char *file_ext);
char *get_relative_file_address(String_View http_request_address);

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

// String Views that are created with dynamic memory strings should be destroyed after use
void destroy_sv(String_View sv)
{
    free(sv.data);
    sv.data = NULL;
    return;
}

// Converts a String View back to a c-string
// Returns Pointer to dynamic memory -> free when done
char *sv_to_cstring(String_View sv)
{
    if (sv.count == 0)
        return "";

    char *c_string = (char *)malloc(sv.count + 1);
    for (int i = 0; i < sv.count; i++)
    {
        c_string[i] = *(sv.data + i);
    }
    c_string[sv.count] = '\0';
    return c_string;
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

// Handle one client
// void pointer wird von pthread verlangt
int handle_connection(void *arg)
{

    int connection_socket = *(int *)arg;
    free(arg);

    // buffer to store recieved data in
    char *buffer = (char *)malloc(BUFFER_SIZE * sizeof(char));
    char *response_buffer = (char *)malloc(BUFFER_SIZE * sizeof(char));
    Http_Request request;

    // Recieving a new message
    ssize_t n = recv(connection_socket, buffer, BUFFER_SIZE - 1, 0);
    if (n <= 0)
    {
        free(buffer);
        free(response_buffer);
        perror("Recieving failed");
        exit(EXIT_FAILURE);
    };
    buffer[n] = '\0';

    // Get important information about the request
    request = handle_request(buffer);
    // get the relative address of the file that should be returned
    char *relative_address = get_relative_file_address(request.file_path);

    // writes a http response into the response buffer
    create_http_response(response_buffer, relative_address, "html");
    // Sending a message over the established connection
    send(connection_socket, response_buffer, strlen(response_buffer), 0);

    // clean up calls
    free(relative_address);
    relative_address = NULL;
    free(response_buffer);
    response_buffer = NULL;
    free(buffer);
    buffer = NULL;
    close(connection_socket);

    return 0;
}

// writes the correct http response into the response buffer
// TODO find better solution for error page addresses
void create_http_response(char *response_buffer, char *file_name, char *file_ext)
{

    size_t response_len = 0;
    const char *mime_type = get_mime_type(file_ext);
    int http_response_code;
    char *http_response_status;

    // Add supported error codes here
    if (sv_equal_to_cstring(sv(file_name), ERRORPATH_400))
    {
        http_response_code = 400;
        http_response_status = "BAD REQUEST";
    }
    else
    {
        http_response_code = 200;
        http_response_status = "OK";
    }

    int file_fd = open(file_name, O_RDONLY);
    char *header = (char *)malloc(BUFFER_SIZE * sizeof(char));

    // If the file is not found
    if (file_fd == -1)
    {
        snprintf(header, BUFFER_SIZE * sizeof(char),
                 "HTTP/1.1 404 NOT FOUND\r\n"
                 "Content-Type: text/html\r\n"
                 "\r\n"
                 "\0");
        // Return the 404 page
        file_fd = open(ERRORPATH_404, O_RDONLY);
        if (file_fd == -1)
        {
            perror("404 page does not exist");
            exit(EXIT_FAILURE);
        }
    }
    else
    {
        snprintf(header, BUFFER_SIZE * sizeof(char),
                 "HTTP/1.1 %i %s\r\n"
                 "Content-Type: %s\r\n"
                 "\r\n"
                 "\0",
                 http_response_code, http_response_status, mime_type);
    }

    // get the file size
    struct stat file_stat;
    fstat(file_fd, &file_stat);
    off_t file_size = file_stat.st_size;

    // copy the header to the response
    memcpy(response_buffer, header, strlen(header));
    response_len += strlen(header) * sizeof(char);

    // copy file to response
    ssize_t bytes_read;
    while ((bytes_read = read(file_fd, response_buffer + response_len, BUFFER_SIZE - response_len - 1)) > 0)
    {
        response_len += bytes_read;
    }
    // Add null terminator
    response_buffer[response_len] = '\0';
    free(header);
    close(file_fd);
}

// returns a Http_Request to an error page with the error-code 400
// change local address if needed
Http_Request generate_bad_request()
{
    Http_Request bad_request;
    bad_request.http_method = sv("GET");

    // Change address here if needed
    String_View error_sv = sv(ERRORPATH_400);
    sv_chop_left(&error_sv, 1);
    bad_request.file_path = error_sv;
    bad_request.http_version = sv("HTTP/1.1");
    return bad_request;
}

// Creates a Http_Request Struct with the data from the http header
Http_Request handle_request(char *buffer)
{
    // String View is used to perform String operations needed
    String_View buffer_sv = sv(buffer);
    // getting first line, wich contains most important informations
    String_View first_line = sv_chop_by_delim(&buffer_sv, '\n');
    // stores the result
    Http_Request request;

    // if the first line is empty an empty request struct will be returned
    if (first_line.count == 0)
    {
        return generate_bad_request();
    }

    // Splitting the first line into the three parts
    request.http_method = sv_chop_by_delim(&first_line, ' ');
    request.file_path = sv_chop_by_delim(&first_line, ' ');
    request.http_version = first_line;

    // VALIDATION
    // If one element is missing
    if (request.file_path.count == 0 || request.http_method.count == 0 || request.http_version.count == 0)
    {
        return generate_bad_request();
    }
    if (!sv_equal_to_cstring(request.http_method, "GET"))
    {
        return generate_bad_request();
    }

    return request;
}

// returns a String that contains the correct relative address of the requested file
// String points to dynamic memory -> free after use
char *get_relative_file_address(String_View http_request_address)
{
    String_View result = http_request_address;
    // Remove first '/'
    sv_chop_left(&result, 1);
    result = sv_chop_by_delim(&result, '.');

    if (result.count == 0)
    {
        return strdup("./index.html");
    }
    // Characters could be used to access higher paths outside of the server directory
    if (result.data[0] == '.' || result.data[0] == '/')
    {
        return strdup("./error/404.html");
    }
    if (result.count > MAX_FILE_PATH_LENGTH)
    {
        printf("%.*s\n", result.count, result.data);
        return strdup("./error/404.html");
    }

    // Add the "./" infront of the path
    char *filepath = (char *)malloc(MAX_FILE_PATH_LENGTH * sizeof(char) + 3); // +3 because of the two additional characters and the null terminator
    char *result_string = sv_to_cstring(result);                              // snprintf only accepts c strings
    // adding ./ to result and storing new string in filepath
    snprintf(filepath, MAX_FILE_PATH_LENGTH * sizeof(char) + 3, "./%s.html", result_string);
    printf("%s\n", filepath);

    free(result_string);
    result_string = NULL;

    return filepath;
}

int main()
{
    // socket descriptors
    int sock_fd;
    int opt = 1;
    // stores information like port and addresses to allow connections from
    struct sockaddr_in address;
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

    // Main loop
    // 1. Accept new client from sock_fd and save it in connection_socket
    // 2. Handle connection_socket in handle_connection and send a response with threads
    // 3. Close thread
    while (1)
    {
        struct sockaddr_in client_addr;
        socklen_t client_addr_len = sizeof(client_addr);
        // the connection socket of the current connection
        int *connection_socket = malloc(sizeof(int));

        // Accepting incoming connections and saving them in the new_socket variable
        if ((*connection_socket = accept(sock_fd, (struct sockaddr *)&client_addr, &client_addr_len)) < 0)
        {
            perror("Accepting connection failed");
            exit(EXIT_FAILURE);
        };

        // Handling the accepted connections with threads
        pthread_t tid;
        if (pthread_create(&tid, NULL, handle_connection, connection_socket) != 0)
        {
            perror("pthread_create");
            close(*connection_socket);
            free(connection_socket);
            continue;
        }
        pthread_detach(tid);
    }

    close(sock_fd);
    return 0;
}