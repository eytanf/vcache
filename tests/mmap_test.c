#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
#include <string.h>

#define DEVICE_PATH "/dev/vcache"
#define PAGE_SIZE 4096
#define NUM_PAGES 2
#define MAP_SIZE (PAGE_SIZE * NUM_PAGES)

int main() {
    int fd = open(DEVICE_PATH, O_RDWR);
    if (fd < 0) {
        perror("Failed to open device");
        return 1;
    }

    char *map = mmap(NULL, MAP_SIZE, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (map == MAP_FAILED) {
        perror("Failed to mmap");
        close(fd);
        return 1;
    }

    printf("Mapped memory at %p\n", map);

    // Trigger fault on first page
    printf("Reading from first page (should be daemon data)...\n");
    printf("Read from first page: %s\n", map);
    printf("Writing to first page...\n");
    strcpy(map, "Hello from page 1!");
    printf("Read from first page after write: %s\n", map);

    // Trigger fault on second page
    printf("Reading from second page (should be daemon data)...\n");
    printf("Read from second page: %s\n", map + PAGE_SIZE);
    printf("Writing to second page...\n");
    strcpy(map + PAGE_SIZE, "Hello from page 2!");
    printf("Read from second page after write: %s\n", map + PAGE_SIZE);

    if (munmap(map, MAP_SIZE) < 0) {
        perror("Failed to munmap");
    }

    close(fd);
    printf("Test completed successfully\n");
    return 0;
}
