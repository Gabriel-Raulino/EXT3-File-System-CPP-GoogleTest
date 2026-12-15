#include "fs.h"
#include <string>
#include <iostream>
#include <fstream>
#include <cmath>
#include <cstring>

using namespace std;

/*
typedef struct {
    unsigned char IS_USED;             // 0x01 se utilizado, 0x00 se livre
    unsigned char IS_DIR;              // 0x01 se diretorio, 0x00 se arquivo
    char NAME[10];                     // nome do arquivo/dir
    char SIZE;                         // tamanho do arquivo/dir em bytes
    unsigned char DIRECT_BLOCKS[3];    
    unsigned char INDIRECT_BLOCKS[3];
    unsigned char DOUBLE_INDIRECT_BLOCKS[3];
} INODE;
*/


/**
 * @brief Inicializa um sistema de arquivos que simula EXT3
 * @param fsFileName nome do arquivo que contém sistema de arquivos que simula EXT3 (caminho do arquivo no sistema de arquivos local)
 * @param blockSize tamanho em bytes do bloco
 * @param numBlocks quantidade de blocos
 * @param numInodes quantidade de inodes
 */
void initFs(const std::string fsFileName, const char blockSize, const char numBlocks, const char numInodes)
{
    fstream file{fsFileName, ios::in | ios::out | ios::trunc | ios::binary};
    if(!file.is_open())
    {
        cout << "Erro ao abrir o arquivo" << endl;
        exit(EXIT_FAILURE);
    }
    
    file.write((char*)&blockSize, sizeof(char));
    file.write((char*)&numBlocks, sizeof(char));
    file.write((char*)&numInodes, sizeof(char));
    
    char mapa_bits[(int)ceil(numBlocks/8.0)];
    memset(mapa_bits, 0, (int)ceil(numBlocks/8.0));
    mapa_bits[0]=0x01;
    file.write(mapa_bits, (int)ceil(numBlocks/8.0));

    INODE vetor_inodes[numInodes];
    memset(vetor_inodes, 0, sizeof(INODE) * numInodes);
    vetor_inodes[0].IS_USED = 1;
    vetor_inodes[0].IS_DIR = 1;
    strcpy(vetor_inodes[0].NAME, "/");
    file.write((char*)&vetor_inodes, sizeof(INODE)*numInodes);
    
    char dir_raiz=0x00;
    file.write((char*)&dir_raiz, sizeof(char));
    
    char vetor_blocos[numBlocks*blockSize];
    memset(vetor_blocos, 0, numBlocks*blockSize);
    file.write(vetor_blocos, numBlocks*blockSize);
}

/**
 * @brief Adiciona um novo arquivo dentro do sistema de arquivos que simula EXT3. O sistema já deve ter sido inicializado.
 * @param fsFileName arquivo que contém um sistema sistema de arquivos que simula EXT3.
 * @param filePath caminho completo novo arquivo dentro sistema de arquivos que simula EXT3.
 * @param fileContent conteúdo do novo arquivo
 */
void addFile(const std::string fsFileName, const std::string filePath, const std::string fileContent)
{
    fstream file{fsFileName, ios::in | ios::out | ios::binary};
    char blockSize;
    file.read((char*)&blockSize, sizeof(char));
    char numBlocks;
    file.read((char*)&numBlocks, sizeof(char));
    char numInodes;
    file.read((char*)&numInodes, sizeof(char));
    
    char mapa_bits[(int)ceil(numBlocks/8.0)];
    file.read(mapa_bits, (int)ceil(numBlocks/8.0));
    
    INODE vetor_inodes[numInodes];
    file.read((char*)&vetor_inodes, sizeof(INODE)*numInodes);
    
    char dir_raiz;
    file.read((char*)&dir_raiz, sizeof(char));
    
    char vetor_blocos[numBlocks*blockSize];
    file.read(vetor_blocos, numBlocks*blockSize);
    
    int inode_livre;
    for(int i=0;i<numInodes;i++)
    {
        if(vetor_inodes[i].IS_USED==0)
        {
            inode_livre=i;
            break;
        }
    }
    
    string nome_arquivo;
    string diretorio_pai;
    size_t pos;
    pos =filePath.find_last_of('/');
    nome_arquivo=filePath.substr(pos+1);
    if(pos==0)
    {
        diretorio_pai="/";
        //cout << "DIRETORIO PAI: " << diretorio_pai << endl;
    }
    else
    {
        diretorio_pai=filePath.substr(1, pos-1);
        //cout << "DIRETORIO PAI: " << diretorio_pai << endl;
    }
    
    int blocos_necessarios = ceil((float)fileContent.length()/blockSize);
    int blocos_alocados[blocos_necessarios];
    int blocos_encontrados=0;
    for(int i=0; i<numBlocks; i++)
    {
        if(blocos_encontrados==blocos_necessarios)
        {
            break;
        }
        
        int pos_byte=i/8;
        int pos_bit=i%8;
        
        if((mapa_bits[pos_byte] & (1 << pos_bit))==0)
        {
            mapa_bits[pos_byte]+=(1<<pos_bit);
            blocos_alocados[blocos_encontrados]=i;
            blocos_encontrados++;
        }
    }
    
    vetor_inodes[inode_livre].IS_USED=1;
    vetor_inodes[inode_livre].IS_DIR=0;
    vetor_inodes[inode_livre].SIZE=fileContent.length();
    strcpy(vetor_inodes[inode_livre].NAME, nome_arquivo.c_str());
    
    for(int i=0;i<blocos_necessarios;i++)
    {
        vetor_inodes[inode_livre].DIRECT_BLOCKS[i]=blocos_alocados[i];
    }
    
    int pos_char=0;
    
    for(int i=0;i<blocos_necessarios;i++)
    {
        int bloco_fisico=vetor_inodes[inode_livre].DIRECT_BLOCKS[i];
        int byte_inicial=bloco_fisico*blockSize;
        for(int j=0; j<blockSize; j++)
        {
            if(pos_char<fileContent.length())
            {
                vetor_blocos[byte_inicial+j]=fileContent[pos_char];
                pos_char++;
            }
        }
    }
    
    int inode_pai=-1;
    for(int i=0; i<numInodes;i++)
    {
        if(vetor_inodes[i].IS_DIR==1 && strcmp(vetor_inodes[i].NAME, diretorio_pai.c_str())==0)
        {
            inode_pai=i;
            break;
        }
    }
    
    int tamanho_pai=vetor_inodes[inode_pai].SIZE;
    int indice_direct_pai=tamanho_pai/blockSize;
    int byte_bloco=tamanho_pai%blockSize;
    if(tamanho_pai>0 && byte_bloco==0)
    {
        for(int i=0;i<numBlocks;i++)
        {
            int pos_byte=i/8;
            int pos_bit=i%8;
            
            if((mapa_bits[pos_byte] & (1 << pos_bit))==0)
            {
                mapa_bits[pos_byte]+=(1<<pos_bit);
                vetor_inodes[inode_pai].DIRECT_BLOCKS[indice_direct_pai]=i;
                break;
            }
        }
    }
    
    int bloco_fisico_pai=vetor_inodes[inode_pai].DIRECT_BLOCKS[indice_direct_pai];
    int byte_inicial_pai=bloco_fisico_pai*blockSize;
    vetor_blocos[byte_inicial_pai+byte_bloco]=inode_livre;
    vetor_inodes[inode_pai].SIZE++;
    
    file.seekp(0);
    
    file.write((char*)&blockSize, sizeof(char));
    file.write((char*)&numBlocks, sizeof(char));
    file.write((char*)&numInodes, sizeof(char));
    file.write(mapa_bits, (int)ceil(numBlocks/8.0));
    file.write((char*)&vetor_inodes, sizeof(INODE)*numInodes);
    file.write((char*)&dir_raiz, sizeof(char));
    file.write(vetor_blocos, numBlocks*blockSize);
    
    
}

/**
 * @brief Adiciona um novo diretório dentro do sistema de arquivos que simula EXT3. O sistema já deve ter sido inicializado.
 * @param fsFileName arquivo que contém um sistema sistema de arquivos que simula EXT3.
 * @param dirPath caminho completo novo diretório dentro sistema de arquivos que simula EXT3.
 */
void addDir(const std::string fsFileName, const std::string dirPath)
{
    fstream file{fsFileName, ios::in | ios::out | ios::binary};
    char blockSize;
    file.read((char*)&blockSize, sizeof(char));
    char numBlocks;
    file.read((char*)&numBlocks, sizeof(char));
    char numInodes;
    file.read((char*)&numInodes, sizeof(char));
    
    char mapa_bits[(int)ceil(numBlocks/8.0)];
    file.read(mapa_bits, (int)ceil(numBlocks/8.0));
    
    INODE vetor_inodes[numInodes];
    file.read((char*)&vetor_inodes, sizeof(INODE)*numInodes);
    
    char dir_raiz;
    file.read((char*)&dir_raiz, sizeof(char));
    
    char vetor_blocos[numBlocks*blockSize];
    file.read(vetor_blocos, numBlocks*blockSize);
    
    int inode_livre;
    for(int i=0;i<numInodes;i++)
    {
        if(vetor_inodes[i].IS_USED==0)
        {
            inode_livre=i;
            break;
        }
    }
    
    string nome_arquivo;
    string diretorio_pai;
    size_t pos;
    pos =dirPath.find_last_of('/');
    nome_arquivo=dirPath.substr(pos+1);
    if(pos==0)
    {
        diretorio_pai="/";
        //cout << "DIRETORIO PAI: " << diretorio_pai << endl;
    }
    else
    {
        diretorio_pai=dirPath.substr(1, pos-1);
        //cout << "DIRETORIO PAI: " << diretorio_pai << endl;
    }
    

    
    vetor_inodes[inode_livre].IS_USED=1;
    vetor_inodes[inode_livre].IS_DIR=1;
    vetor_inodes[inode_livre].SIZE=0;
    strcpy(vetor_inodes[inode_livre].NAME, nome_arquivo.c_str());
    
    for(int i=0;i<numBlocks;i++)
        {
            int pos_byte=i/8;
            int pos_bit=i%8;
            
            if((mapa_bits[pos_byte] & (1 << pos_bit))==0)
            {
                mapa_bits[pos_byte]+=(1<<pos_bit);
                vetor_inodes[inode_livre].DIRECT_BLOCKS[0]=i;
                break;
            }
        }



    int inode_pai=-1;
    
    if(diretorio_pai == "/")
    {
        inode_pai=dir_raiz;
    }
    
    else
    {
        for(int i=0; i<numInodes;i++)
        {
            if(vetor_inodes[i].IS_DIR==1 && strcmp(vetor_inodes[i].NAME, diretorio_pai.c_str())==0)
            {
                inode_pai=i;
                break;
            }
        }
    }
    

    
    int tamanho_pai=vetor_inodes[inode_pai].SIZE;
    int indice_direct_pai=tamanho_pai/blockSize;
    int byte_bloco=tamanho_pai%blockSize;
    if(byte_bloco==0)
    {
        for(int i=0;i<numBlocks;i++)
        {
            int pos_byte=i/8;
            int pos_bit=i%8;
            
            if((mapa_bits[pos_byte] & (1 << pos_bit))==0)
            {
                mapa_bits[pos_byte]+=(1<<pos_bit);
                vetor_inodes[inode_pai].DIRECT_BLOCKS[indice_direct_pai]=i;
                break;
            }
        }
    }
    
    int bloco_fisico_pai=vetor_inodes[inode_pai].DIRECT_BLOCKS[indice_direct_pai];
    int byte_inicial_pai=bloco_fisico_pai*blockSize;
    vetor_blocos[byte_inicial_pai+byte_bloco]=inode_livre;
    vetor_inodes[inode_pai].SIZE++;
    
    file.seekp(0);
    
    file.write((char*)&blockSize, sizeof(char));
    file.write((char*)&numBlocks, sizeof(char));
    file.write((char*)&numInodes, sizeof(char));
    file.write(mapa_bits, (int)ceil(numBlocks/8.0));
    file.write((char*)&vetor_inodes, sizeof(INODE)*numInodes);
    file.write((char*)&dir_raiz, sizeof(char));
    file.write(vetor_blocos, numBlocks*blockSize);
}

/**
 * @brief Remove um arquivo ou diretório (recursivamente) de um sistema de arquivos que simula EXT3. O sistema já deve ter sido inicializado.
 * @param fsFileName arquivo que contém um sistema sistema de arquivos que simula EXT3.
 * @param path caminho completo do arquivo ou diretório a ser removido.
 */
void remove(const std::string fsFileName, const std::string path)
{
    fstream file{fsFileName, ios::in | ios::out | ios::binary};
    char blockSize;
    file.read((char*)&blockSize, sizeof(char));
    char numBlocks;
    file.read((char*)&numBlocks, sizeof(char));
    char numInodes;
    file.read((char*)&numInodes, sizeof(char));
    
    char mapa_bits[(int)ceil(numBlocks/8.0)];
    file.read(mapa_bits, (int)ceil(numBlocks/8.0));
    
    INODE vetor_inodes[numInodes];
    file.read((char*)&vetor_inodes, sizeof(INODE)*numInodes);
    
    char dir_raiz;
    file.read((char*)&dir_raiz, sizeof(char));
    
    char vetor_blocos[numBlocks*blockSize];
    file.read(vetor_blocos, numBlocks*blockSize);
    
    
    string nome_arquivo;
    string diretorio_pai;
    size_t pos;
    pos =path.find_last_of('/');
    nome_arquivo=path.substr(pos+1);
    if(pos==0)
    {
        diretorio_pai="/";
        //cout << "DIRETORIO PAI: " << diretorio_pai << endl;
    }
    else
    {
        diretorio_pai=path.substr(1, pos-1);
        //cout << "DIRETORIO PAI: " << diretorio_pai << endl;
    }
    
    int inode_pai=-1;
    
    if(diretorio_pai == "/")
    {
        inode_pai=dir_raiz;
    }
    
    else
    {
        for(int i=0; i<numInodes;i++)
        {
            if(vetor_inodes[i].IS_DIR==1 && strcmp(vetor_inodes[i].NAME, diretorio_pai.c_str())==0)
            {
                inode_pai=i;
                break;
            }
        }
    }
    
    
    int tamanho_pai=vetor_inodes[inode_pai].SIZE;
    int indice_direct_pai=tamanho_pai/blockSize;
    int byte_bloco=tamanho_pai%blockSize;
    int inode_alvo;
    int pos_k=-1;
    for(int i=0;i<numInodes;i++)
    {
        if(vetor_inodes[i].IS_USED==1 && strcmp(vetor_inodes[i].NAME, nome_arquivo.c_str())==0)
        {
            vetor_inodes[i].IS_USED=0;
            inode_alvo=i;
            int qtd_blocos;
            if(vetor_inodes[i].IS_DIR==1 && vetor_inodes[i].SIZE==0)
            {
                qtd_blocos=1;
            }
            else
            {
                qtd_blocos=ceil((float)vetor_inodes[i].SIZE/blockSize);
            }
            for(int j=0;j<qtd_blocos;j++)
            {
                int bloco_fisico_alvo = vetor_inodes[i].DIRECT_BLOCKS[j];
                int pos_byte = bloco_fisico_alvo /8;
                int pos_bit = bloco_fisico_alvo%8;
                mapa_bits[pos_byte] -= (1<<pos_bit);
            }
            break;
        }
    }
    for (int k=0;k<tamanho_pai;k++)
    {
        int bloco_direct = k/blockSize;
        int deslocamento = k%blockSize;
        int bloco_fisico = vetor_inodes[inode_pai].DIRECT_BLOCKS[bloco_direct];
        int posicao_fisica = (bloco_fisico * blockSize)+deslocamento;
        if(vetor_blocos[posicao_fisica]==(char)inode_alvo)
        {
            pos_k = k;
            break;
        }
    }
    
    if(pos_k!=-1 && pos_k < tamanho_pai-1)
    {
        for (int j=pos_k;j<tamanho_pai-1;j++)
        {
            int bloco_direct = j/blockSize;
            int deslocamento = j%blockSize;
            int bloco_fisico = vetor_inodes[inode_pai].DIRECT_BLOCKS[bloco_direct];
            int posicao_fisica_atual = (bloco_fisico * blockSize)+deslocamento;
            
            int bloco_direct_prox = (j+1)/blockSize;
            int deslocamento_prox = (j+1)%blockSize;
            int bloco_fisico_prox = vetor_inodes[inode_pai].DIRECT_BLOCKS[bloco_direct_prox];
            int posicao_fisica_prox = (bloco_fisico_prox * blockSize)+deslocamento_prox;
            
            vetor_blocos[posicao_fisica_atual]=vetor_blocos[posicao_fisica_prox];
        }
    }
    
    vetor_inodes[inode_pai].SIZE--;
    
    int novo_tamanho=vetor_inodes[inode_pai].SIZE;
    if(novo_tamanho > 0 && novo_tamanho%blockSize==0)
    {
        int pos_bloco_vazio = novo_tamanho / blockSize;
        int bloco_fisico_vazio = vetor_inodes[inode_pai].DIRECT_BLOCKS[pos_bloco_vazio];
        
        int pos_byte=bloco_fisico_vazio/8;
        int pos_bit=bloco_fisico_vazio%8;
        
        mapa_bits[pos_byte] -= (1 << pos_bit);
        vetor_inodes[inode_pai].DIRECT_BLOCKS[pos_bloco_vazio]=0;
    }
    
    
    
    file.seekp(0);
    
    file.write((char*)&blockSize, sizeof(char));
    file.write((char*)&numBlocks, sizeof(char));
    file.write((char*)&numInodes, sizeof(char));
    file.write(mapa_bits, (int)ceil(numBlocks/8.0));
    file.write((char*)&vetor_inodes, sizeof(INODE)*numInodes);
    file.write((char*)&dir_raiz, sizeof(char));
    file.write(vetor_blocos, numBlocks*blockSize);
    
}

/**
 * @brief Move um arquivo ou diretório em um sistema de arquivos que simula EXT3. O sistema já deve ter sido inicializado.
 * @param fsFileName arquivo que contém um sistema sistema de arquivos que simula EXT3.
 * @param oldPath caminho completo do arquivo ou diretório a ser movido.
 * @param newPath novo caminho completo do arquivo ou diretório.
 */
void move(const std::string fsFileName, const std::string oldPath, const std::string newPath)
{
    fstream file{fsFileName, ios::in | ios::out | ios::binary};
    char blockSize;
    file.read((char*)&blockSize, sizeof(char));
    char numBlocks;
    file.read((char*)&numBlocks, sizeof(char));
    char numInodes;
    file.read((char*)&numInodes, sizeof(char));
    
    char mapa_bits[(int)ceil(numBlocks/8.0)];
    file.read(mapa_bits, (int)ceil(numBlocks/8.0));
    
    INODE vetor_inodes[numInodes];
    file.read((char*)&vetor_inodes, sizeof(INODE)*numInodes);
    
    char dir_raiz;
    file.read((char*)&dir_raiz, sizeof(char));
    
    char vetor_blocos[numBlocks*blockSize];
    file.read(vetor_blocos, numBlocks*blockSize);
    
    string nome_arquivo_antigo;
    string diretorio_pai_antigo;
    size_t pos_antigo;
    pos_antigo =oldPath.find_last_of('/');
    nome_arquivo_antigo=oldPath.substr(pos_antigo+1);
    if(pos_antigo==0)
    {
        diretorio_pai_antigo="/";
        //cout << "DIRETORIO PAI: " << diretorio_pai << endl;
    }
    else
    {
        diretorio_pai_antigo=oldPath.substr(1, pos_antigo-1);
        //cout << "DIRETORIO PAI: " << diretorio_pai << endl;
    }
    
    
    string nome_arquivo_novo;
    string diretorio_pai_novo;
    size_t pos_novo;
    pos_novo =newPath.find_last_of('/');
    nome_arquivo_novo=newPath.substr(pos_novo+1);
    if(pos_novo==0)
    {
        diretorio_pai_novo="/";
        //cout << "DIRETORIO PAI: " << diretorio_pai << endl;
    }
    else
    {
        diretorio_pai_novo=newPath.substr(1, pos_novo-1);
        //cout << "DIRETORIO PAI: " << diretorio_pai << endl;
    }
        
    int inode_alvo;
    for(int i=0; i<numInodes;i++)
    {
        if(vetor_inodes[i].IS_USED==1 && vetor_inodes[i].NAME == nome_arquivo_antigo)
        {
            inode_alvo=i;
            break;
        }
    }
    
    int inode_pai_antigo=-1;
    int inode_pai_novo=-1;
    
    if(diretorio_pai_antigo == "/")
    {
        inode_pai_antigo=dir_raiz;
    }
    
    else
    {
        for(int i=0; i<numInodes;i++)
        {
            if(vetor_inodes[i].IS_DIR==1 && strcmp(vetor_inodes[i].NAME, diretorio_pai_antigo.c_str())==0)
            {
                inode_pai_antigo=i;
                break;
            }
        }
    }
    
    
    if(diretorio_pai_novo == "/")
    {
        inode_pai_novo=dir_raiz;
    }
    
    else
    {
        for(int i=0; i<numInodes;i++)
        {
            if(vetor_inodes[i].IS_DIR==1 && strcmp(vetor_inodes[i].NAME, diretorio_pai_novo.c_str())==0)
            {
                inode_pai_novo=i;
                break;
            }
        }
    }
    

    memset(vetor_inodes[inode_alvo].NAME, 0, 10);
    strcpy(vetor_inodes[inode_alvo].NAME, nome_arquivo_novo.c_str());
    
    
    if(inode_pai_antigo!=inode_pai_novo)
    {
        int tamanho_pai_antigo=vetor_inodes[inode_pai_antigo].SIZE;
        int indice_direct_pai=tamanho_pai_antigo/blockSize;
        int byte_bloco=tamanho_pai_antigo%blockSize;
        int pos_k=-1;
        
        for (int k=0;k<tamanho_pai_antigo;k++)
        {
            int bloco_direct = k/blockSize;
            int deslocamento = k%blockSize;
            int bloco_fisico = vetor_inodes[inode_pai_antigo].DIRECT_BLOCKS[bloco_direct];
            int posicao_fisica = (bloco_fisico * blockSize)+deslocamento;
            if(vetor_blocos[posicao_fisica]==(char)inode_alvo)
            {
                pos_k = k;
                break;
            }
        }
        
        if(pos_k!=-1 && pos_k < tamanho_pai_antigo-1)
        {
            for (int j=pos_k;j<tamanho_pai_antigo-1;j++)
            {
                int bloco_direct = j/blockSize;
                int deslocamento = j%blockSize;
                int bloco_fisico = vetor_inodes[inode_pai_antigo].DIRECT_BLOCKS[bloco_direct];
                int posicao_fisica_atual = (bloco_fisico * blockSize)+deslocamento;
                
                int bloco_direct_prox = (j+1)/blockSize;
                int deslocamento_prox = (j+1)%blockSize;
                int bloco_fisico_prox = vetor_inodes[inode_pai_antigo].DIRECT_BLOCKS[bloco_direct_prox];
                int posicao_fisica_prox = (bloco_fisico_prox * blockSize)+deslocamento_prox;
                
                vetor_blocos[posicao_fisica_atual]=vetor_blocos[posicao_fisica_prox];
            }
        }
        vetor_inodes[inode_pai_antigo].SIZE--;
        int novo_tamanho_antigo=vetor_inodes[inode_pai_antigo].SIZE;
        if(novo_tamanho_antigo > 0 && novo_tamanho_antigo%blockSize==0)
        {
            int pos_bloco_vazio = novo_tamanho_antigo / blockSize;
            int bloco_fisico_vazio = vetor_inodes[inode_pai_antigo].DIRECT_BLOCKS[pos_bloco_vazio];
            
            int pos_byte=bloco_fisico_vazio/8;
            int pos_bit=bloco_fisico_vazio%8;
            
            mapa_bits[pos_byte] -= (1 << pos_bit);
            vetor_inodes[inode_pai_antigo].DIRECT_BLOCKS[pos_bloco_vazio]=0;
        }
        
        
        int tamanho_pai_novo=vetor_inodes[inode_pai_novo].SIZE;
        int indice_direct_pai_novo=tamanho_pai_novo/blockSize;
        int byte_bloco_novo=tamanho_pai_novo%blockSize;
        if(tamanho_pai_novo>0 && byte_bloco_novo==0)
        {
            for(int i=0;i<numBlocks;i++)
            {
                int pos_byte=i/8;
                int pos_bit=i%8;
                
                if((mapa_bits[pos_byte] & (1 << pos_bit))==0)
                {
                    mapa_bits[pos_byte]+=(1<<pos_bit);
                    vetor_inodes[inode_pai_novo].DIRECT_BLOCKS[indice_direct_pai_novo]=i;
                    break;
                }
            }
        }
        
        int bloco_fisico_pai=vetor_inodes[inode_pai_novo].DIRECT_BLOCKS[indice_direct_pai_novo];
        int byte_inicial_pai=bloco_fisico_pai*blockSize;
        vetor_blocos[byte_inicial_pai+byte_bloco_novo]=inode_alvo;
        vetor_inodes[inode_pai_novo].SIZE++;
        
    }
    
    file.seekp(0);
    
    file.write((char*)&blockSize, sizeof(char));
    file.write((char*)&numBlocks, sizeof(char));
    file.write((char*)&numInodes, sizeof(char));
    file.write(mapa_bits, (int)ceil(numBlocks/8.0));
    file.write((char*)&vetor_inodes, sizeof(INODE)*numInodes);
    file.write((char*)&dir_raiz, sizeof(char));
    file.write(vetor_blocos, numBlocks*blockSize);
}
