#include <unistd.h>     // read, write, close

/* Este é o código do servidor */
#include <sys/types.h>
#include <sys/fcntl.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netdb.h>
#include <sys/stat.h>

#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <pthread.h>

#define MAX_CLIENTS   100
#define SERVER_PORT 12345       /* arbitrário, mas cliente e servidor devem combinar. eh a porta de escuta do servidor. */
#define BUF_SIZE     4096           /* tamanho do bloco de transferência */
#define QUEUE_SIZE     10
#define MYGET           1
#define MYLASTACCESS    2
#define ERROR          -1

#define TRUE            1
#define FALSE           0
#define boolean       int

typedef struct {
    char *v_ids[MAX_CLIENTS];
    time_t v_lastacc[MAX_CLIENTS];
    int num_clients;
    pthread_mutex_t mtx;
} ServerState;

typedef struct {
    int sa;
    ServerState *state;
} ClientArgs;


void fatal(char *string)
{
    printf("%s\n", string);
    exit(1);
}

boolean getMessageType(char *token) {
    if (strcmp("MYGET",token) == 0) {
        return MYGET;
    } else if (strcmp("MYLASTACCESS", token) == 0) {
        return MYLASTACCESS;
    } else {
        return ERROR;
    }
}

boolean decodeMessage(char *buf, char **id_client, char **file_name) {
    char *token = NULL;
    const char *delim = " ";
    boolean type;

    token = strtok(buf, delim);
    *id_client = token;
    token = strtok(NULL, delim);
    type = getMessageType(token);
    if (type == MYGET) {
        token = strtok(NULL, delim);
        *file_name = token;
        token = strtok(NULL, delim);
        if (strcmp("CZP", token) == 0) {
            printf("Mensagem recebida com sucesso!\n");
        }
    } else if (type == MYLASTACCESS) {
        token = strtok(NULL, delim);
        *file_name = NULL;
        if (strcmp("CZP", token) == 0) {
            printf("Mensagem recebida com sucesso!\n");
        }
    } 
    return type;
}

void writeErrorMsg (char *string, int sa) {
    write(sa, string, strlen(string));
}

int findId (char *id, char **id_vector, int num_clients) {
    boolean found = FALSE;
    int i = 0;
    while (i < num_clients && !found) {
        if (strcmp(id_vector[i], id) == 0) {
            found = TRUE;
            return i;
        }
        i++;
    }
    return -1;
}

int getContentLength (int fd) {
    struct stat st;
    fstat(fd, &st);
    return st.st_size;
}

void* client_handler(void *arg) {
    ClientArgs *cargs = (ClientArgs *)arg;
    int sa = cargs->sa;
    ServerState *state = cargs->state;

    int fd, bytes;
    char buf[BUF_SIZE];
    char msg[128];
    char *id_client = NULL, *file_name = NULL;
    boolean msg_type;

    read(sa, buf, BUF_SIZE);
    msg_type = decodeMessage(buf, &id_client, &file_name); 
    if (msg_type == ERROR) {
        writeErrorMsg("CZP ERROR\nConnection Failed\n", sa);
        close(sa);
        free(cargs);
        return NULL;
    }

    if (msg_type == MYGET) {
        time_t now;
        time(&now);
        pthread_mutex_lock(&state->mtx);
        int client_index = findId(id_client, state->v_ids, state->num_clients);
        if (client_index == -1) {
            if (state->num_clients < MAX_CLIENTS) {
                state->v_ids[state->num_clients] = strdup(id_client);
                state->v_lastacc[state->num_clients] = now;
                state->num_clients++;
            }
        } else {
            state->v_lastacc[client_index] = now;
        }
        pthread_mutex_unlock(&state->mtx);
    
        fd = open(file_name, O_RDONLY);
        if (fd < 0) {
            writeErrorMsg("CZP ERROR\nFile Not Found\n", sa);
            close(sa);
            free(cargs);
            return NULL;
        }
    
        int content_len = getContentLength(fd);
        snprintf(msg, sizeof(msg), "CZP OK\nContent-Length: %d\n", content_len);
        write(sa, msg, strlen(msg));
    
        while(1) {
            bytes = read(fd, buf, BUF_SIZE);
            if (bytes <= 0) break;
            write(sa, buf, bytes);
        }
        close(fd);
    } else if (msg_type == MYLASTACCESS) {
        char body[128];
        pthread_mutex_lock(&state->mtx);
        int client_index = findId(id_client, state->v_ids, state->num_clients);
        if (client_index == -1) {
            strcpy(body, "null\n");
        } else {
            char *time_str = ctime(&state->v_lastacc[client_index]);
            if (time_str != NULL) {
                strncpy(body, time_str, sizeof(body) - 1);
                body[sizeof(body) - 1] = '\0';
            } else {
                strcpy(body, "null\n");
            }
        }
        pthread_mutex_unlock(&state->mtx);

        int content_len = (int)strlen(body);
        snprintf(msg, sizeof(msg), "CZP OK\nContent-Length: %d\n", content_len);
        write(sa, msg, strlen(msg));
        write(sa, body, content_len);
    }

    close(sa);
    free(cargs);
    return NULL;
}

int main(int argc, char *argv[]) {
    int s, b, l, sa, on = 1;
    struct sockaddr_in channel; /* mantém endereço IP */
 
    ServerState state;
    state.num_clients = 0;
    pthread_mutex_init(&state.mtx, NULL);

    /* Monta estrutura de endereços para vincular ao soquete. */
    memset(&channel, 0, sizeof(channel));
    channel.sin_family = AF_INET;
    channel.sin_addr.s_addr = htonl(INADDR_ANY);
    channel.sin_port = htons(SERVER_PORT);

    /* Abertura passiva. Espera a conexão. */
    s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP); /* cria soquete */
    if (s < 0) fatal("socket failed");
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, (char *) &on, sizeof(on));

    b = bind(s, (struct sockaddr *) &channel, sizeof(channel));
    if (b < 0) fatal("bind failed");

    l = listen(s, QUEUE_SIZE); /* especifica tamanho da fila */
    if (l < 0) fatal("listen failed");
    
    /* O soquete agora está preparado e vinculado. Espera conexão e a processa. */
    while (1) {
        sa = accept(s, 0, 0); 
        if (sa < 0) {
            fatal("accept failed");
            continue;
        }

        ClientArgs *cargs = (ClientArgs *)malloc(sizeof(ClientArgs));
        if(!cargs) {
            writeErrorMsg("CZP ERROR\nServer Out Of Memory\n", sa);
            close(sa);
            continue;
        }
        cargs->sa = sa;
        cargs->state = &state;

        pthread_t th;
        if (pthread_create(&th, NULL, client_handler, cargs) != 0) {
            writeErrorMsg("CZP ERROR\nServer Thread Creation Failed\n", sa);
            close(sa);
            free(cargs);
            continue;
        }
        pthread_detach(th); 
    }

}