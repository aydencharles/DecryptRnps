#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <unistd.h>

#define RNPS_DEVICE        "/dev/rnps"
#define RNPS_DECRYPT_IOCTL 0xC0105203
#define RNPS_OPEN_ERROR    0x800F1213
#define RNPS_DEFAULT_ERROR 0x800F1225

typedef struct {
    int type;
    int req_id;
    int priority;
    int msg_id;
    int target_id;
    int user_id;
    int unk1;
    int unk2;
    int app_id;
    int error_num;
    int unk3;
    char use_icon_image_uri;
    char message[1024];
    char uri[1024];
    char unkstr[1024];
} SceNotificationRequest;

_Static_assert(sizeof(SceNotificationRequest) == 0xC30,
               "SceNotificationRequest size");

int sceKernelSendNotificationRequest(int device, SceNotificationRequest *req,
                                     size_t size, int blocking);

struct rnps_decrypt_args {
    void *buffer;
    int size;
    int error;
};

_Static_assert(sizeof(struct rnps_decrypt_args) == 0x10, "rnps ioctl arg size");

static const struct {
    const char *input;
    const char *output;
} k_default_jobs[] = {
    {"/system_ex/rnps/apps/NPXS40002/application.ps.bundle",
     "/data/NPXS40002.original.bin"},
    {"/system_ex/rnps/apps/NPXS40008/application.ps.bundle",
     "/data/NPXS40008.original.bin"},
    {"/mnt/rnps/apps/NPXS40002/application.ps.bundle",
     "/data/NPXS40002.ota.bin"},
    {"/mnt/rnps/apps/NPXS40008/application.ps.bundle",
     "/data/NPXS40008.ota.bin"},
};

static void printf_notification(const char *fmt, ...) {
    SceNotificationRequest noti;
    va_list args;

    memset(&noti, 0, sizeof(noti));

    va_start(args, fmt);
    vsnprintf(noti.message, sizeof(noti.message), fmt, args);
    va_end(args);

    noti.type = 0;
    noti.unk3 = 0;
    noti.use_icon_image_uri = 1;
    noti.target_id = -1;
    snprintf(noti.uri, sizeof(noti.uri), "cxml://psnotification/tex_icon_system");

    sceKernelSendNotificationRequest(0, &noti, sizeof(noti), 0);
    printf("%s\n", noti.message);
}

static int read_full(int fd, void *buf, size_t size) {
    unsigned char *dst = buf;
    size_t off = 0;

    while (off < size) {
        ssize_t n = read(fd, dst + off, size - off);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }
        if (n == 0) {
            return -1;
        }
        off += (size_t)n;
    }
    return 0;
}

static int write_full(int fd, const void *buf, size_t size) {
    const unsigned char *src = buf;
    size_t off = 0;

    while (off < size) {
        ssize_t n = write(fd, src + off, size - off);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }
        if (n == 0) {
            return -1;
        }
        off += (size_t)n;
    }
    return 0;
}

static int rnps_decrypt_block(void *buffer, int size) {
    struct rnps_decrypt_args args;
    int handle;
    int error;

    handle = open(RNPS_DEVICE, O_RDWR);
    if (handle < 0) {
        return RNPS_OPEN_ERROR;
    }

    args.buffer = buffer;
    args.size = size;
    args.error = (int)RNPS_DEFAULT_ERROR;

    if (ioctl(handle, RNPS_DECRYPT_IOCTL, &args) < 0) {
        close(handle);
        return -1;
    }

    error = args.error;
    close(handle);
    return error;
}

static int decrypt(const char *input, const char *output) {
    struct stat st;
    unsigned char *buf = NULL;
    int in_fd = -1;
    int out_fd = -1;
    int res = -1;

    in_fd = open(input, O_RDONLY);
    if (in_fd < 0) {
        printf_notification("open failed: %s", input);
        return -1;
    }

    if (fstat(in_fd, &st) < 0 || st.st_size <= 0) {
        printf_notification("stat failed: %s", input);
        goto done;
    }
    if (st.st_size > INT_MAX) {
        printf_notification("file too large: %s", input);
        goto done;
    }

    buf = malloc((size_t)st.st_size);
    if (!buf) {
        printf_notification("malloc failed");
        goto done;
    }
    if (read_full(in_fd, buf, (size_t)st.st_size) < 0) {
        printf_notification("read failed: %s", input);
        goto done;
    }
    close(in_fd);
    in_fd = -1;

    res = rnps_decrypt_block(buf, (int)st.st_size);
    printf_notification("decrypt %08X", (unsigned)res);
    if (res < 0) {
        goto done;
    }

    out_fd = open(output, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (out_fd < 0) {
        printf_notification("create failed: %s", output);
        res = -1;
        goto done;
    }
    if (write_full(out_fd, buf, (size_t)st.st_size) < 0) {
        printf_notification("write failed: %s", output);
        res = -1;
        goto done;
    }

    printf_notification("wrote %s", output);
    res = 0;

done:
    if (in_fd >= 0) {
        close(in_fd);
    }
    if (out_fd >= 0) {
        close(out_fd);
    }
    free(buf);
    return res;
}

int main(int argc, char **argv) {
    int failed = 0;
    int i;

    if (argc > 1) {
        if (((argc - 1) % 2) != 0) {
            printf_notification("usage: input output [input output ...]");
            return 1;
        }
        for (i = 1; i < argc; i += 2) {
            if (decrypt(argv[i], argv[i + 1]) != 0) {
                failed++;
            }
        }
        return failed ? 1 : 0;
    }

    for (i = 0; i < (int)(sizeof(k_default_jobs) / sizeof(k_default_jobs[0])); i++) {
        if (decrypt(k_default_jobs[i].input, k_default_jobs[i].output) != 0) {
            failed++;
        }
    }
    return failed ? 1 : 0;
}
