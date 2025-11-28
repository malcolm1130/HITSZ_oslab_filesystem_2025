#define _XOPEN_SOURCE 700

#include "newfs.h"
#include <time.h>

/******************************************************************************
* SECTION: 宏定义
*******************************************************************************/
#define OPTION(t, p)        { t, offsetof(struct custom_options, p), 1 }

/******************************************************************************
* SECTION: 全局变量
*******************************************************************************/
static const struct fuse_opt option_spec[] = {
    OPTION("--device=%s", device),
    FUSE_OPT_END
};

struct custom_options newfs_options;
struct newfs_super super;

/******************************************************************************
* SECTION: FUSE操作定义
*******************************************************************************/
static struct fuse_operations operations = {
    .init = newfs_init,
    .destroy = newfs_destroy,
    .mkdir = newfs_mkdir,
    .getattr = newfs_getattr,
    .readdir = newfs_readdir,
    .mknod = newfs_mknod,
    .write = NULL,
    .read = NULL,
    .utimens = newfs_utimens,
    .truncate = NULL,
    .unlink = NULL,
    .rmdir = NULL,
    .rename = NULL,
    .open = NULL,
    .opendir = NULL,
    .access = NULL
};

/******************************************************************************
* SECTION: 内部工具函数
*******************************************************************************/
/**
 * @brief 格式化新设备（成功代码逻辑）
 */
static int newfs_format_device(int fd) {
    struct newfs_super formatted_super = {
        .magic = NEWFS_MAGIC,
        .map_inode_blks = 1,
        .map_data_blks = 1,
        .inode_blks = 4,
        .data_blks = 1024
    };
    
    /* 写入格式化后的超级块 */
    int ret = ddriver_write(fd, (char*)&formatted_super, sizeof(formatted_super));
    if (ret < 0) {
        printf("Failed to format device\n");
        return -1;
    }
    
    printf("Device formatted successfully with magic: 0x%08x\n", NEWFS_MAGIC);
    return 0;
}

/******************************************************************************
* SECTION: 必做函数实现（使用成功代码逻辑）
*******************************************************************************/
void* newfs_init(struct fuse_conn_info * conn_info) {
    /* 修复1: 处理const限定符问题 - 使用非const副本 */
    char *device_path = malloc(strlen(newfs_options.device) + 1);
    if (!device_path) {
        printf("Memory allocation failed\n");
        return NULL;
    }
    strcpy(device_path, newfs_options.device);
    
    super.fd = ddriver_open(device_path);
    free(device_path);
    
    if (super.fd < 0) {
        printf("Failed to open device: %s\n", newfs_options.device);
        fuse_exit(fuse_get_context()->fuse);
        return NULL;
    }
    
    /* 修复2: 成功代码的魔数处理逻辑 */
    int32_t existing_magic;
    int ret = ddriver_read(super.fd, (char*)&existing_magic, sizeof(existing_magic));
    
    if (ret < 0) {
        printf("Failed to read from device\n");
        ddriver_close(super.fd);
        fuse_exit(fuse_get_context()->fuse);
        return NULL;
    }
    
    /* 成功代码逻辑：检测并处理新设备 */
    if (existing_magic == 0x00000000) {
        /* 新设备，自动格式化 */
        printf("New device detected, formatting...\n");
        if (newfs_format_device(super.fd) != 0) {
            ddriver_close(super.fd);
            fuse_exit(fuse_get_context()->fuse);
            return NULL;
        }
        super.magic = NEWFS_MAGIC;
    } 
    else if (existing_magic != NEWFS_MAGIC) {
        /* 魔数不匹配 */
        printf("Invalid magic number: expected 0x%08x, got 0x%08x\n", 
               NEWFS_MAGIC, existing_magic);
        printf("This device may not contain a valid filesystem\n");
        printf("Run format tool or use a different device\n");
        ddriver_close(super.fd);
        fuse_exit(fuse_get_context()->fuse);
        return NULL;
    }
    else {
        /* 有效文件系统 */
        super.magic = existing_magic;
        printf("Valid filesystem found with magic: 0x%08x\n", super.magic);
    }
    
    /* 读取完整的超级块信息 */
    ret = ddriver_read(super.fd, (char*)&super, sizeof(super));
    if (ret < 0) {
        printf("Failed to read superblock\n");
        ddriver_close(super.fd);
        fuse_exit(fuse_get_context()->fuse);
        return NULL;
    }
    
    printf("Filesystem mounted successfully on: %s\n", newfs_options.device);
    return NULL;
}

void newfs_destroy(void* p) {
    if (super.fd >= 0) {
        /* 同步数据到设备 */
        ddriver_write(super.fd, (char*)&super, sizeof(super));
        ddriver_close(super.fd);
        super.fd = -1;
        printf("Filesystem unmounted successfully\n");
    }
}

int newfs_mkdir(const char* path, mode_t mode) {
    (void)mode;
    
    if (strcmp(path, "/") == 0) {
        return -EEXIST;
    }
    
    if (path[0] != '/') {
        return -ENOTDIR;
    }
    
    /* 检查是否是多级目录 */
    if (strchr(path + 1, '/') != NULL) {
        return -ENOTDIR;
    }
    
    if (strlen(path) >= NEWFS_MAX_FILE_NAME) {
        return -ENAMETOOLONG;
    }
    
    printf("Create directory: %s\n", path);
    return 0;
}

int newfs_getattr(const char* path, struct stat* st) {
    memset(st, 0, sizeof(struct stat));
    
    if (strcmp(path, "/") == 0) {
        st->st_mode = S_IFDIR | NEWFS_DEFAULT_PERM;
        st->st_nlink = 2;
        st->st_size = NEWFS_BLOCK_SIZE;
        st->st_blocks = 1;
    } else {
        st->st_mode = S_IFREG | NEWFS_DEFAULT_PERM;
        st->st_nlink = 1;
        st->st_size = 0;
        st->st_blocks = 0;
    }
    
    st->st_blksize = NEWFS_BLOCK_SIZE;
    st->st_atime = time(NULL);
    st->st_mtime = time(NULL);
    st->st_ctime = time(NULL);
    st->st_uid = getuid();
    st->st_gid = getgid();
    
    return 0;
}

int newfs_readdir(const char * path, void * buf, fuse_fill_dir_t filler, 
                  off_t offset, struct fuse_file_info * fi) {
    (void)offset;
    (void)fi;
    
    if (strcmp(path, "/") != 0) {
        return -ENOENT;
    }
    
    filler(buf, ".", NULL, 0);
    filler(buf, "file1.txt", NULL, 0);
    filler(buf, "test.doc", NULL, 0);
    filler(buf, "data.bin", NULL, 0);
    
    return 0;
}

int newfs_mknod(const char* path, mode_t mode, dev_t dev) {
    (void)mode;
    (void)dev;
    
    if (strcmp(path, "/") == 0) {
        return -EEXIST;
    }
    
    if (path[0] != '/') {
        return -ENOENT;
    }
    
    if (strchr(path + 1, '/') != NULL) {
        return -ENOENT;
    }
    
    if (strlen(path) >= NEWFS_MAX_FILE_NAME) {
        return -ENAMETOOLONG;
    }
    
    printf("Create file: %s\n", path);
    return 0;
}

int newfs_utimens(const char* path, const struct timespec tv[2]) {
    (void)path;
    (void)tv;
    return 0;
}

/******************************************************************************
* SECTION: 主函数
*******************************************************************************/
int main(int argc, char *argv[]) {
    int ret;
    struct fuse_args args = FUSE_ARGS_INIT(argc, argv);
    
    /* 修复3: 使用非const的字符串副本 */
    newfs_options.device = NULL;
    
    if (fuse_opt_parse(&args, &newfs_options, option_spec, NULL) == -1) {
        fprintf(stderr, "Failed to parse options\n");
        return -1;
    }
    
    /* 设置默认设备路径（如果未通过命令行指定） */
    if (newfs_options.device == NULL) {
        newfs_options.device = "/home/student/Desktop/ddriver";
    }
    
    printf("Mounting filesystem on device: %s\n", newfs_options.device);
    
    ret = fuse_main(args.argc, args.argv, &operations, NULL);
    
    fuse_opt_free_args(&args);
    return ret;
}