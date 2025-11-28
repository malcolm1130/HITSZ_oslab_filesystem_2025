#ifndef _TYPES_H_
#define _TYPES_H_

#define MAX_NAME_LEN    128  


struct custom_options {
	const char*        device;
};

struct newfs_super {
    int fd;                                         /* 虚拟磁盘对应的文件描述符 */
    int32_t magic;                                  /* 魔数 */
    int32_t map_inode_blks;                         /* inode位图占用的块数 */
    int32_t map_data_blks;                          /* 数据块位图占用的块数 */
    int32_t inode_blks;                             /* inode区占用的块数 */
    int32_t data_blks;                              /* 数据区占用的块数 */
};

struct newfs_inode {
    uint16_t mode;                                  /* 文件类型和权限 */
    uint16_t link;                                  /* 链接数 */
    int32_t size;                                   /* 文件大小 */
    int32_t dir_cnt;                                /* 目录项数量（仅目录有效） */
    int32_t blk_pointer[6];                         /* 数据块指针（直接索引） */
    int32_t inode_no;                               /* inode编号 */
};

struct newfs_dentry {
    char name[MAX_NAME_LEN];                 /* 文件名 */
    int32_t inode_no;                               /* 对应的inode编号 */
};

#endif /* _TYPES_H_ */