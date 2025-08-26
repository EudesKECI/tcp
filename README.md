# Mini-TCP : Implémentation pédagogique en C

## Description
Ce projet consiste en une **implémentation simplifiée du protocole TCP** en langage C, construite sur des sockets UDP, sous forme d'un mini chat entre le client et le server.  
L’objectif principal est **pédagogique** :permettre de comprendre le fonctionnement des mécanismes fondamentaux de TCP tels que le **handshake, la transmission fiable des données et la fermeture de connexion**.

---

## Fonctionnalités principales
1. **Établissement de connexion (3-way handshake)**  
   - SYN → SYN-ACK → ACK  
   - Permet d’établir une connexion fiable entre client et serveur.

2. **Transmission de données fiable**  
   - Les segments incluent un numéro de séquence et un numéro d’acquittement (ACK).  
   - Le client envoie des données, le serveur les reçoit et confirme la réception.

3. **Fermeture de connexion (4-way handshake)**  
   - FIN → ACK → FIN → ACK  
   - Assure une terminaison propre et ordonnée de la communication.

4. **Structure des segments TCP personnalisés**  
   - `seq_num` : numéro de séquence  
   - `ack_num` : numéro d’acquittement  
   - `flags` : indicateurs (SYN, ACK, FIN)  
   - `length` : longueur des données  

   - `data` : charge utile (max 512 octets)
     
   ---
   
   ## Documentation
   - [manuel du linux man 7](https://man7.org/linux/man-pages/man2/socket.2.html)
   - [developpez.com](https://broux.developpez.com/articles/c/sockets/)
   - [build-your-own-x](https://github.com/codecrafters-io/build-your-own-x?tab=readme-ov-file#build-your-own-network-stack)
   - [chatgpt](chatgpt.com)
   - Tutoriels Youtube sur les bases de la programmation en C.
