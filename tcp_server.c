/**
Author: Ayon Chakraborty
Client program: mp3 music streaming via TCP socket
Server program: Part of class class demos for CS3205

Dependency: mpg123 [sudo apt install mpg123]
**/
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <sys/sendfile.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <dirent.h>
#include <string.h>
#include <pthread.h>


#define PORT 8800
#define BUF_SIZE 4096
#define BUFFER_SIZE 1024
#define MAX_FILENAME_LENGTH 50

ssize_t sendfile_socket(int out_fd, int in_fd, off_t *offset, size_t count) {
    ssize_t total_sent = 0;
    off_t orig_offset = *offset;

    while (count > 0) {
        char buf[BUF_SIZE];
        ssize_t bytes_read = pread(in_fd, buf, sizeof(buf), *offset);

        if (bytes_read == -1) {
            perror("Error reading file");
            return -1;
        }

        if (bytes_read == 0) {
            // End of file
            break;
        }

        ssize_t bytes_sent = send(out_fd, buf, bytes_read, 0);

        if (bytes_sent == -1) {
            perror("Error sending data");
            return -1;
        }

        *offset += bytes_sent;
        count -= bytes_sent;
        total_sent += bytes_sent;
    }

    *offset = orig_offset + total_sent;
    return total_sent;
}


void stream_mp3(int client_socket, int song_number) {
    char *filename = (char *)malloc(MAX_FILENAME_LENGTH * sizeof(char));
    snprintf(filename, MAX_FILENAME_LENGTH, "music/%d.mp3", song_number);    
    int mp3_fd = open(filename, O_RDONLY);
    if (mp3_fd == -1) {
        perror("Error opening MP3 file");
        //exit(EXIT_FAILURE);
    }

    // Send the file using sendfile_socket
    off_t offset = 0;
    struct stat file_stat;
    fstat(mp3_fd, &file_stat);
    size_t remaining_bytes = file_stat.st_size;
       
        
    while (remaining_bytes > 0) {    
        //ssize_t bytes_read = sendfile(client_socket, mp3_fd, NULL, remaining_bytes);
        ssize_t bytes_read = sendfile_socket(client_socket, mp3_fd, &offset, remaining_bytes);
        
        if (bytes_read == -1) {
            perror("Error sending MP3 file");
            exit(EXIT_FAILURE);
        }

        remaining_bytes -= bytes_read;

        // Adjust the sleep time to control the streaming speed
        usleep(1e4); // 10ms delay
    }
    close(mp3_fd);
    return;
}


void *handle_client(void *arg) {
    int client_socket = *((int *)arg);
    char buffer[BUFFER_SIZE];
    ssize_t bytes_received;


    // Receive and handle client commands
    while ((bytes_received = recv(client_socket, buffer, sizeof(buffer), 0)) > 0) {
		stream_mp3(client_socket, atoi(buffer));

    }
    // Close the client socket
    close(client_socket);
    pthread_exit(NULL);
}


int main() {

    int server_socket, client_socket;
    struct sockaddr_in server_addr, client_addr;
    socklen_t addr_len = sizeof(client_addr);
    pthread_t thread_id;
    
    // Create socket
    server_socket = socket(AF_INET, SOCK_STREAM, 0);
    if (server_socket == -1) {
        perror("Error creating socket");
        exit(EXIT_FAILURE);
    }

    	
    // Initialize server address structure
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(PORT);
    
    
    int opt = 1;
	if (setsockopt(server_socket, SOL_SOCKET, SO_REUSEADDR | SO_REUSEPORT, &opt, sizeof(opt))){
        	perror("setsockopt");
        	exit(1);
    	}

    // Bind the socket
    if (bind(server_socket, (struct sockaddr*)&server_addr, sizeof(server_addr)) == -1) {
        perror("Error binding socket");
        exit(EXIT_FAILURE);
    }

    // Listen for incoming connections
    if (listen(server_socket, 5) == -1) {
        perror("Error listening for connections");
        exit(EXIT_FAILURE);
    }

    printf("Server listening on port %d...\n", PORT);

    while (1) {
        // Accept a connection
        client_socket = accept(server_socket, (struct sockaddr*)&client_addr, &addr_len);
        if (client_socket == -1) {
            perror("Error accepting connection");
            continue;
        }

        printf("Connection accepted from %s:%d\n", inet_ntoa(client_addr.sin_addr), ntohs(client_addr.sin_port));

            
        // Create a new thread for each connected client
        if (pthread_create(&thread_id, NULL, handle_client, (void *)&client_socket) != 0) {
            perror("Error creating thread");
            close(client_socket);
        }

        // Detach the thread to clean up resources when it finishes
        pthread_detach(thread_id);
    }

    // Close the server socket
    close(server_socket);

    return 0;
}
