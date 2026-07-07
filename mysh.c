#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <signal.h>
#include <errno.h>



void reap_background(void){
    while(waitpid(-1, NULL, WNOHANG) > 0){
    }
}


int main(void){
    signal(SIGINT, SIG_IGN);
    char text[100];
    char *argv[64];
    int count = 0;

    while(1){
        reap_background();
        printf("mysh > ");
        if(fgets(text,sizeof(text), stdin) == NULL) break;
        text[strcspn(text, "\n")] = 0;
            

            count = 0;
            char *com = strtok(text, " \t");
            while(com != NULL){
                argv[count++] = com;
                com = strtok(NULL, " \t");
            }

        argv[count] = NULL;

        int background = 0;

        if(count > 0 && strcmp(argv[count - 1], "&") == 0){
            background = 1;
            argv[count - 1] = NULL;
            count--;
            }



        char **cmds[16];
        int num_cmds = 1;
        cmds[0] = argv;

        for(int i = 0; argv[i] != NULL; i++){      
            if(strcmp(argv[i], "|") == 0){
                argv[i] = NULL;                    
                cmds[num_cmds++] = &argv[i + 1];   
            }
        }

        if(num_cmds > 1){
            int bad = 0;
                for(int k = 0; k < num_cmds; k++){
        if(cmds[k][0] == NULL){
            bad = 1;
            break;                 
        }
        }
        if(bad){
        fprintf(stderr, "mysh: syntax error near |\n");
        continue;                 
        }

        int fds[15][2];
        pid_t pids[16];
        int made = 0;


        int pipe_fail = 0;
        for(int p = 0; p < num_cmds - 1; p++){
            if(pipe(fds[p]) == -1){
                perror("pipe");
                pipe_fail = 1;
                break;
    }
}
        if(pipe_fail) continue;

        for(int k = 0; k < num_cmds; k++){
            pid_t pid = fork();
            if(pid < 0){
                perror("fork");
                break;
            }
            pids[made++] = pid;
            if(pid == 0){
                if(k > 0){
                    if(dup2(fds[k - 1][0], 0) == -1){
                        perror("dup2");
                        _exit(1);
                }
                }
                if(k < num_cmds - 1){
                    if(dup2(fds[k][1], 1) == -1){
                    perror("dup2");
                    _exit(1);
                    }
                }
                for(int p = 0; p < num_cmds - 1; p++){
                    close(fds[p][0]);
                    close(fds[p][1]);
                }
                signal(SIGINT, SIG_DFL);
                execvp(cmds[k][0], cmds[k]);
                perror("execution failed");
                _exit(127);   
            }
        }

        for(int p = 0; p < num_cmds - 1; p++){
            close(fds[p][0]);
            close(fds[p][1]);
        }
        if(background){
        printf("[background pipeline]\n");
        } else {
        for(int k = 0; k < made; k++){        
        waitpid(pids[k], NULL, 0);
            }
        }
        
        continue;
        }


        int append = 0;

            char *outfile;
            char *infile;
            outfile = NULL;
            infile = NULL;


            for(int i = 0; argv[i] != NULL; i++){
                if(strcmp(argv[i], ">>") == 0){
                    append = 1;
                    outfile = argv[i + 1];
                    argv[i] = NULL;
                    break;
                }

                if(strcmp(argv[i], ">") == 0){
                    outfile = argv[i + 1];
                    argv[i] = NULL;
                    break;
                }

                if(strcmp(argv[i], "<") == 0){
                    infile = argv[i + 1];
                    argv[i] = NULL;
                    break;
                }
                           
            
            }   


        if(argv[0] == NULL) continue;
        if(strcmp(argv[0], "exit") == 0) break;


        if(strcmp(argv[0], "cd") == 0){
            if(argv[1] != NULL){
                if(chdir(argv[1]) == -1) perror("cd");

            } else{
            chdir(getenv("HOME"));
            }
             continue;

            
        }


       if(strcmp(argv[0], "pwd" ) == 0){
            char buf[256];
            getcwd(buf, sizeof(buf));
            printf("%s\n", buf);
            continue;
       }
            
        pid_t pid = fork();
        
        if(pid < 0){
            perror("fork"); continue;
        }

        if(pid == 0){
            if(outfile !=NULL){
                int fd = open(outfile, append ? (O_WRONLY|O_CREAT|O_APPEND)
                              : (O_WRONLY|O_CREAT|O_TRUNC), 0644);
                if(fd == -1){
                perror("file issue");
                _exit(1);
            }
                dup2(fd,1);
                close(fd);
            }
            if(infile != NULL){
                int fd = open(infile, O_RDONLY);
                if(fd == -1){
                    perror("file issue");
                    _exit(1);
                }
                dup2(fd, 0);
                close(fd);
            }
            signal(SIGINT, SIG_DFL);
            execvp(argv[0], argv);
            perror("execution failed");
            _exit(127);
        }


        else if(pid > 0){
            if(background){
            printf("[%d]\n", pid);
            } 
            else {
            waitpid(pid, NULL, 0);
            }

        }
    
    }
    

    return 0;

}