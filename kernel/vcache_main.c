#include "vcache.h"

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Eytan");
MODULE_DESCRIPTION("Userspace-Backed Virtual Memory Cache");
MODULE_VERSION("0.1");

static int major;
static struct class *vcache_class = NULL;
static struct device *vcache_device = NULL;

static int vcache_open(struct inode *inode, struct file *file) {
    pr_info("vcache: device opened\n");
    return 0;
}

static int vcache_release(struct inode *inode, struct file *file) {
    pr_info("vcache: device closed\n");
    return 0;
}

static struct vcache_req_internal {
    struct vcache_request req;
    struct completion done;
    struct page *page;
    bool pending;
} current_req;

static DECLARE_WAIT_QUEUE_HEAD(daemon_wait);
static DEFINE_MUTEX(req_mutex);

static long vcache_ioctl(struct file *file, unsigned int cmd, unsigned long arg) {
    switch (cmd) {
        case VCACHE_GET_REQUEST: {
            pr_info("vcache: daemon waiting for request\n");
            if (wait_event_interruptible(daemon_wait, current_req.pending))
                return -ERESTARTSYS;

            mutex_lock(&req_mutex);
            pr_info("vcache: sending request to daemon for index %lu\n", current_req.req.index);
            if (copy_to_user((void __user *)arg, &current_req.req, sizeof(struct vcache_request))) {
                mutex_unlock(&req_mutex);
                return -EFAULT;
            }
            mutex_unlock(&req_mutex);
            return 0;
        }
        case VCACHE_FILL_PAGE: {
            struct vcache_page_data data;
            void *kaddr;

            if (copy_from_user(&data, (void __user *)arg, sizeof(struct vcache_page_data)))
                return -EFAULT;

            pr_info("vcache: daemon filling page for index %lu\n", data.index);
            mutex_lock(&req_mutex);
            if (!current_req.pending || data.index != current_req.req.index) {
                mutex_unlock(&req_mutex);
                return -EINVAL;
            }

            kaddr = kmap_local_page(current_req.page);
            if (copy_from_user(kaddr, data.data, PAGE_SIZE)) {
                kunmap_local(kaddr);
                mutex_unlock(&req_mutex);
                return -EFAULT;
            }
            kunmap_local(kaddr);

            current_req.pending = false;
            complete(&current_req.done);
            mutex_unlock(&req_mutex);
            return 0;
        }
    }
    return -ENOTTY;
}

static vm_fault_t vcache_vm_fault(struct vm_fault *vmf) {
    struct page *page;
    unsigned long address = vmf->address;

    pr_info("vcache: fault at address 0x%lx\n", address);

    page = alloc_page(GFP_HIGHUSER | __GFP_ZERO);
    if (!page)
        return VM_FAULT_OOM;

    mutex_lock(&req_mutex);
    current_req.req.address = address;
    current_req.req.index = (address - vmf->vma->vm_start) >> PAGE_SHIFT;
    current_req.page = page;
    init_completion(&current_req.done);
    current_req.pending = true;
    mutex_unlock(&req_mutex);

    wake_up_interruptible(&daemon_wait);

    wait_for_completion(&current_req.done);

    vmf->page = page;
    return 0;
}

static const struct vm_operations_struct vcache_vm_ops = {
    .fault = vcache_vm_fault,
};

static int vcache_mmap(struct file *file, struct vm_area_struct *vma) {
    vma->vm_ops = &vcache_vm_ops;
    pr_info("vcache: mmap called\n");
    return 0;
}

static const struct file_operations vcache_fops = {
    .owner = THIS_MODULE,
    .open = vcache_open,
    .release = vcache_release,
    .mmap = vcache_mmap,
    .unlocked_ioctl = vcache_ioctl,
};

static int __init vcache_init(void) {
    major = register_chrdev(0, DEVICE_NAME, &vcache_fops);
    if (major < 0) {
        pr_alert("vcache: failed to register major number\n");
        return major;
    }

    vcache_class = class_create(CLASS_NAME);
    if (IS_ERR(vcache_class)) {
        unregister_chrdev(major, DEVICE_NAME);
        return PTR_ERR(vcache_class);
    }

    vcache_device = device_create(vcache_class, NULL, MKDEV(major, 0), NULL, DEVICE_NAME);
    if (IS_ERR(vcache_device)) {
        class_destroy(vcache_class);
        unregister_chrdev(major, DEVICE_NAME);
        return PTR_ERR(vcache_device);
    }

    pr_info("vcache: module loaded with major %d\n", major);
    return 0;
}

static void __exit vcache_exit(void) {
    device_destroy(vcache_class, MKDEV(major, 0));
    class_destroy(vcache_class);
    unregister_chrdev(major, DEVICE_NAME);
    pr_info("vcache: module unloaded\n");
}

module_init(vcache_init);
module_exit(vcache_exit);
