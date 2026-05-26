#ifndef MINIT_COMMANDS_H
#define MINIT_COMMANDS_H

int cmd_init(void);
int cmd_add(int argc, char **argv);
int cmd_rm(int argc, char **argv);
int cmd_mv(int argc, char **argv);
int cmd_status(void);
int cmd_commit(int argc, char **argv);
int cmd_log(void);
int cmd_fsck(void);

#endif
