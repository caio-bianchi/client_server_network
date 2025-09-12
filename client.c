#include "client.h"

// ./client {id} {ip} {port} MyGet {filename}
// ./client {id} {ip} {port} MyLastAccess

int main(int argc, char **argv)
{
    check_user_params(argc, argv);

    int socket_desc;
    char buffer[BUF_SIZE]; /* buffer para arquivo de entrada */
    char *file_name = NULL,
         *server_ip_string = argv[2], // IP em formato de string
             *command = argv[4],
         *server_port_str = argv[3],
         *request_msg;

    int server_port;

    if (strcmp(server_port_str, "def") == 0)
        server_port = DEFAULT_SERVER_PORT;
    else
        server_port = atoi(server_port_str);
    if (server_port <= 0 || server_port > 65535)
        fatal("invalid server port");

    /* Geração da mensagem conforme o comando */
    request_msg = generate_message(argc, argv, &file_name);

    /* Setup da Conexão */
    socket_desc = setup_connection(server_ip_string, server_port);

    /* Envia o Request para o Server */
    write(socket_desc, request_msg, strlen(request_msg));
    free(request_msg);

    /* Lê e processa a mensagem recebida */
    process_server_response(socket_desc, command, file_name, buffer);

    close(socket_desc);
}

int setup_connection(char *server_ip_string, int server_port)
{
    int socket_desc, cnx;
    struct sockaddr_in channel; /* mantém endereço IP */

    socket_desc = socket(PF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (socket_desc < 0)
        fatal("socket failed");

    memset(&channel, 0, sizeof(channel));
    channel.sin_family = AF_INET; // usando endereços IPV4
    channel.sin_port = htons(server_port);

    channel.sin_addr.s_addr = inet_addr(server_ip_string); // converte IP de string para formato binário
    if (channel.sin_addr.s_addr < 0)
        fatal("inet_addr failed");

    cnx = connect(socket_desc, (struct sockaddr *)&channel, sizeof(channel));
    if (cnx < 0)
        fatal("connect to server failed");

    /* Conexão agora estabelecida */
    return socket_desc;
}

void fatal(char *string)
{
    printf("ERROR: %s\n", string);
    exit(1);
}

char *generateGetMessage(char *client_id, char *file_name)
{
    size_t len = strlen(client_id) + strlen(" MYGET ") + strlen(file_name) + strlen(" CZP") + 1;
    char *message = malloc(len);
    snprintf(message, len, "%s MYGET %s CZP", client_id, file_name);
    return message;
}

char *generateLastAccessMessage(char *client_id)
{
    size_t len = strlen(client_id) + strlen(" MYLASTACCESS ") + strlen(" CZP") + 1;
    char *message = malloc(len);
    snprintf(message, len, "%s MYLASTACCESS CZP", client_id);
    return message;
}

void process_myget_message(char *filename, char *content_start, size_t content_length, int numBytes, char *buffer, int socket_desc)
{
    int fd = open(filename, O_WRONLY | O_CREAT | O_TRUNC, S_IRUSR | S_IWUSR); // Se o arquivo nao existir, cria. Se ele ja existir, apaga tudo e escreve de novo. Com permissões de escrita e leitura.
    if (fd < 0)
        fatal("could not create output file");

    // Potencialmente eu já li alguns bytes do conteúdo, então não preciso lê-los novamente.... MEIO BRONCO, CORRIGIR DPS
    // content_start - buffer = header_size
    // numBytes = numero total de bytes lidos
    size_t numBytes_already_read = numBytes - (content_start - buffer);
    if (numBytes_already_read > content_length)
    {
        numBytes_already_read = content_length;
    }

    size_t remaining_bytes = content_length - numBytes_already_read;

    if (numBytes_already_read > 0)
    {
        write(fd, content_start, numBytes_already_read);
    }

    while (remaining_bytes > 0)
    {
        size_t numBytesToRead;
        if (remaining_bytes < BUF_SIZE)
            numBytesToRead = remaining_bytes;
        else
            numBytesToRead = BUF_SIZE;

        numBytes = read(socket_desc, buffer, numBytesToRead);
        if (numBytes <= 0)
            break;
        write(fd, buffer, numBytes);
        remaining_bytes -= numBytes;
    }

    close(fd);

    if (remaining_bytes == 0)
    {
        // Só exibe sucesso se todos os bytes foram recebidos
        printf("Arquivo '%s' salvo com sucesso!\n", filename);
    }
    else
    {
        // Caso contrário, informa o erro
        fatal("Transferência incompleta. O arquivo pode estar corrompido.\n");
    }
}

void process_mylastaccess_message(char *content_start, size_t content_length, int numBytes, char *buffer, int socket_desc)
{
    int output_fd = 1; // saida padrao

    // Calcula quantos bytes do corpo da mensagem já foram lidos na primeira chamada read()
    size_t numBytes_already_read = numBytes - (content_start - buffer);
    if (numBytes_already_read > content_length)
    {
        numBytes_already_read = content_length;
    }

    // Calcula quantos bytes ainda faltam ser lidos do socket
    size_t remaining_bytes = content_length - numBytes_already_read;

    // Escreve a primeira parte do corpo que já estava no buffer
    if (numBytes_already_read > 0)
    {
        write(output_fd, content_start, numBytes_already_read);
    }

    // Entra em um loop para ler e escrever o restante do corpo da mensagem
    while (remaining_bytes > 0)
    {
        size_t numBytesToRead;
        if (remaining_bytes < BUF_SIZE)
            numBytesToRead = remaining_bytes;
        else
            numBytesToRead = BUF_SIZE;

        numBytes = read(socket_desc, buffer, numBytesToRead);
        if (numBytes <= 0)
            break; // Sai do loop em caso de erro ou fim da conexão

        write(output_fd, buffer, numBytes);
        remaining_bytes -= numBytes;
    }
}

void process_OK_message(char *buffer, char *command, char *filename, int numBytes, int socket_desc)
{
    // A função strstr() localiza a primeira ocorrência de string2 em string1.
    // A função ignora o caractere nulo (\0) que termina string2 no processo correspondente.
    char *content_length_start = strstr(buffer, "Content-Length:");
    char *content_length_end = strstr(content_length_start, "\n");

    size_t content_length = 0;
    sscanf(content_length_start, "Content-Length: %zu", &content_length);

    char *content_start = content_length_end + 1;

    if (strcmp(command, CMD_GET) == 0)
    {
        process_myget_message(filename, content_start, content_length, numBytes, buffer, socket_desc);
    }
    // Processamento do MyLastAccess
    else if (strcmp(command, CMD_LAST) == 0)
    {
        process_mylastaccess_message(content_start, content_length, numBytes, buffer, socket_desc);
    }
}

void process_ERROR_message(char *buffer)
{
    char *error_message = buffer + 10; // Pula "CZP ERROR\n"
    fatal(error_message);
}

void process_server_response(int socket_desc, char *command, char *filename, char * buffer)
{
    // Reads first part of server response.
    int numBytes = read(socket_desc, buffer, BUF_SIZE - 1);
    if (numBytes < 0)
    {
        fatal("erro no read");
    }
    buffer[numBytes] = '\0';

    if (strncmp(buffer, "CZP ERROR", 9) == 0)
    {
        process_ERROR_message(buffer);
    }
    else if (strncmp(buffer, "CZP OK", 6) == 0)
    {
        process_OK_message(buffer, command, filename, numBytes, socket_desc);
    }
    else
    {
        fatal("Invalid message from server.");
    }
}

char *generate_message(int argc, char **argv, char **file_name)
{
    // ./client {id} {ip} {port} MyGet {filename}
    // ./client {id} {ip} {port} MyLastAccess
    char *client_id = argv[1];
    char *command = argv[4];
    char *msg = NULL;

    if (strcmp(CMD_LAST, command) == 0)
    {
        msg = generateLastAccessMessage(client_id);
    }
    else if (strcmp(CMD_GET, command) == 0)
    {
        *file_name = argv[5];
        msg = generateGetMessage(client_id, *file_name);
    }
    else
    {
        fatal("command does not exist");
    }

    return msg;
}

void check_user_params(int argc, char **argv){
    if (argc < 4 ||
        (strcmp(argv[4], CMD_GET) == 0 && argc != 6) ||
        (strcmp(argv[4], CMD_LAST) == 0 && argc != 5))
    {
        fatal("Usage:\n ./client {id} {ip} {port} MyGet {filename}\n"
              " or\n ./client {id} {ip} {port} MyLastAccess\n");
    }
}