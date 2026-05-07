#ifndef VCACHE_UAPI_H
#define VCACHE_UAPI_H

#include <linux/types.h>
#include <linux/ioctl.h>

#define DEVICE_NAME "vcache"
#define CLASS_NAME "vcache_class"

#ifndef __user
#define __user
#endif

struct vcache_request {
    unsigned long address;
    unsigned long index;
    int status;
};

struct vcache_page_data {
    unsigned long index;
    void __user *data;
};

#define VCACHE_IOCTL_MAGIC 'v'
#define VCACHE_GET_REQUEST _IOR(VCACHE_IOCTL_MAGIC, 1, struct vcache_request)
#define VCACHE_FILL_PAGE   _IOW(VCACHE_IOCTL_MAGIC, 2, struct vcache_page_data)

#endif
