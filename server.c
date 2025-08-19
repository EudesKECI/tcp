#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include "tcp.h"

#define PORT 12345

// ========================= Création et Bind du socket =========================

// Crée un socket UDP (simulation du TCP par dessus UDP)
int create_socket()
{
    int sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock == -1)
    {
        perror("erreur de création du socket");
        exit(1);
    }
    return sock;
}

// Associe le socket à une adresse locale (IP:PORT)
void bind_socket(int sockfd, struct sockaddr_in *addr)
{
    addr->sin_family = AF_INET;         // IPV4
    addr->sin_port = htons(PORT);       // Port server
    addr->sin_addr.s_addr = INADDR_ANY; //// Accepte toutes les IP entrantes

    if (bind(sockfd, (struct sockaddr *)addr, sizeof(*addr)) < 0)
    {
        perror("erreur de bind");
        exit(1);
    }
}

// ========================= Établissement de la connexion =========================

// Attend le paquet SYN du client
void wait_for_syn(int sockfd, struct tcp_segment *seg, struct sockaddr_in *client, socklen_t *len)
{
    recvfrom(sockfd, seg, sizeof(*seg), 0, (struct sockaddr *)client, len);
    if (seg->flags & FLAG_SYN)
    {
        printf("[Serveur] Reçu [SYN] (seq=%u)\n", seg->seq_num);
    }
}

// Envoie le paquet SYN+ACK au client
void send_syn_ack(int sockfd, struct tcp_segment *syn_ack, struct sockaddr_in *client, socklen_t len)
{
    memset(syn_ack, 0, sizeof(*syn_ack));
    syn_ack->seq_num = 0; // Séquence initiale
    syn_ack->ack_num = 1; // Accuse réception du SYN
    syn_ack->flags = FLAG_SYN | FLAG_ACK;

    sendto(sockfd, syn_ack, sizeof(*syn_ack), 0, (struct sockaddr *)client, len);
    printf("[Serveur] Envoyé [SYN-ACK] (seq=%u, ack=%u)\n", syn_ack->seq_num, syn_ack->ack_num);
}

// Attend l’ACK final du client (complète le 3-way handshake)
void wait_for_ack(int sockfd, struct tcp_segment *seg, struct sockaddr_in *client, socklen_t *len)
{
    recvfrom(sockfd, seg, sizeof(*seg), 0, (struct sockaddr *)client, len);
    if (seg->flags & FLAG_ACK)
    {
        printf("[Serveur] Reçu [ACK] (seq=%u, ack=%u)\n", seg->seq_num, seg->ack_num);
        printf("[+][+] Connexion établie [+][+]\n");
    }
}

// ========================= Échange de données =========================

// Réception de données depuis le client
void receive_data(int sockfd, struct tcp_segment *seg_client, struct sockaddr_in *client, socklen_t *len)
{
    recvfrom(sockfd, seg_client, sizeof(*seg_client), 0, (struct sockaddr *)client, len);
    printf("[Serveur] Données reçues : \"%s\" (seq=%u, ack=%u, len=%u)\n",
           seg_client->data, seg_client->seq_num,
           seg_client->ack_num, seg_client->length);
}

// Envoi d’un ACK pour accuser réception des données
void send_data_ack(int sockfd,
                   struct tcp_segment *seg_server,
                   struct tcp_segment *seg_client,
                   struct sockaddr_in *client, socklen_t len)
{
    memset(seg_server, 0, sizeof(*seg_server));
    seg_server->seq_num = seg_client->ack_num;
    seg_server->ack_num = seg_client->seq_num + seg_client->length;
    seg_server->flags = FLAG_ACK;

    sendto(sockfd, seg_server, sizeof(*seg_server), 0, (struct sockaddr *)client, len);
    printf("[Serveur] [ACK] envoyé (seq=%u, ack=%u)\n", seg_server->seq_num, seg_server->ack_num);
}

// Envoi de données vers le client
void send_data(int sockfd,
               struct sockaddr_in *client, socklen_t len,
               struct tcp_segment *seg_server, struct tcp_segment *seg_client)
{
    seg_server->flags = 0; // Paquet de données (pas de FIN/ACK/SYN ici)

    char data[1024];
    printf("====> Entrez le message: ");
    fgets(data, sizeof(data), stdin);
    data[strcspn(data, "\n")] = '\0'; // Supprimer le '\n'
    strcpy(seg_server->data, data);
    seg_server->length = strlen(seg_server->data);

    sendto(sockfd, seg_server, sizeof(*seg_server), 0, (struct sockaddr *)client, len);
    printf("[server] Données envoyées : \"%s\", (seq=%u, ack=%u, len=%u)\n",
           seg_server->data, seg_server->seq_num,
           seg_server->ack_num, seg_server->length);
}

// Attend un ACK pour les données envoyées
void wait_data_ack(int sockfd, struct sockaddr_in *client, socklen_t *len, struct tcp_segment *seg_client)
{
    recvfrom(sockfd, seg_client, sizeof(*seg_client), 0, (struct sockaddr *)client, len);
    if (seg_client->flags & FLAG_ACK)
    {
        printf("[Server] [ACK] reçu pour les données (seq=%u, ack=%u)\n", seg_client->seq_num, seg_client->ack_num);
    }
}

// ========================= Fermeture (4-way handshake) =========================

// Attente du FIN du client
void wait_for_client_fin(int sockfd, struct sockaddr_in *client, socklen_t *len,
                         struct tcp_segment *seg_client, struct tcp_segment *seg_server)
{
    recvfrom(sockfd, seg_client, sizeof(*seg_client), 0, (struct sockaddr *)client, len);
    if (seg_client->flags & FLAG_FIN)
    {
        printf("[Serveur] [FIN] reçu (seq=%u, ack=%u)\n", seg_client->seq_num, seg_client->ack_num);

        // Envoyer ACK pour confirmer la fermeture
        memset(seg_server, 0, sizeof(*seg_server));
        seg_server->seq_num = seg_client->ack_num;
        seg_server->ack_num = seg_client->seq_num + 1;
        seg_server->flags = FLAG_ACK;
        sendto(sockfd, seg_server, sizeof(*seg_server), 0, (struct sockaddr *)client, *len);
        printf("[Serveur] [ACK] envoyé (seq=%u, ack=%u)\n", seg_server->seq_num, seg_server->ack_num);
    }
}

// Le serveur envoie son propre FIN
void send_server_fin(int sockfd, struct sockaddr_in *client, socklen_t len, struct tcp_segment *seg_server)
{
    seg_server->flags = FLAG_FIN;
    sendto(sockfd, seg_server, sizeof(*seg_server), 0, (struct sockaddr *)client, len);
    printf("[Serveur] FIN envoyé (seq=%u, ack=%u)\n", seg_server->seq_num, seg_server->ack_num);
}

// Attend le dernier ACK du client (complète le 4-way handshake)
void wait_for_final_ack(int sockfd, struct sockaddr_in *client, socklen_t *len, struct tcp_segment *seg_client)
{
    recvfrom(sockfd, seg_client, sizeof(*seg_client), 0, (struct sockaddr *)client, len);
    if (seg_client->flags & FLAG_ACK)
    {
        printf("[Serveur] [ACK] final reçu (seq=%u, ack=%u)\n", seg_client->seq_num, seg_client->ack_num);
    }
}

// ========================= Programme principal =========================

int main()
{
    int sockfd = create_socket();
    struct sockaddr_in server_addr, client_addr;
    socklen_t addr_len = sizeof(client_addr);
    struct tcp_segment seg_server, seg_client;

    bind_socket(sockfd, &server_addr);
    printf("[Serveur] En attente de connexion...\n");

    // 3-way handshake
    wait_for_syn(sockfd, &seg_client, &client_addr, &addr_len);
    send_syn_ack(sockfd, &seg_server, &client_addr, addr_len);
    wait_for_ack(sockfd, &seg_client, &client_addr, &addr_len);

    // --- Boucle principale (envoi/réception de données) ---
    int connected = 1;
    while (connected)
    {
        // Réception données du client
        receive_data(sockfd, &seg_client, &client_addr, &addr_len);
        // Si le client tape "quit", on démarre la fermeture
        if (strcmp(seg_client.data, "quit") == 0)
        {
            wait_for_client_fin(sockfd, &client_addr, &addr_len, &seg_client, &seg_server);
            send_server_fin(sockfd, &client_addr, addr_len, &seg_server);
            wait_for_final_ack(sockfd, &client_addr, &addr_len, &seg_client);
            connected = 0;
            printf("[+][+] Connexion fermée proprement [+][+]\n");

            break;
        }

        // Sinon, accusé de réception et possibilité d’envoyer un message serveur
        send_data_ack(sockfd, &seg_server, &seg_client, &client_addr, addr_len);

        send_data(sockfd, &client_addr, addr_len, &seg_server, &seg_client);
        wait_data_ack(sockfd, &client_addr, &addr_len, &seg_client);
    }
    // Fermeture du socket local
    close(sockfd);
    return 0;
}
