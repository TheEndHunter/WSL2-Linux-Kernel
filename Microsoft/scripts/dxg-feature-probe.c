// SPDX-License-Identifier: GPL-2.0
/*
 * Read-only GPU feature probe. Build against the kernel tree:
 * cc -Wall -Wextra -Iinclude/uapi Microsoft/scripts/dxg-feature-probe.c -o dxg-feature-probe
 * Run with a known global WDDM feature ID on the Windows host.
 * An unsupported feature may still return EINVAL from the host.
 */
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>
#include <linux/types.h>
#include <misc/d3dkmthk.h>

int main(int argc, char **argv)
{
	struct d3dkmt_isfeatureenabled args = {0};
	char *end;
	unsigned long id;
	int fd, ret;

	if (argc != 2) {
		fprintf(stderr, "Usage: %s GLOBAL_FEATURE_ID\n", argv[0]);
		return 2;
	}
	errno = 0;
	id = strtoul(argv[1], &end, 0);
	if (errno || end == argv[1] || *end || id > UINT32_MAX)
		return 2;

	fd = open("/dev/dxg", O_RDWR | O_CLOEXEC);
	if (fd < 0) {
		perror("open /dev/dxg");
		return 4; /* unavailable on ordinary Linux CI */
	}

	/* A fabricated nonzero handle must remain rejected locally. */
	args.adapter.v = UINT32_MAX;
	args.feature_id = (enum dxgk_feature_id)id;
	ret = ioctl(fd, LX_ISFEATUREENABLED, &args);
	if (ret != -1 || errno != EINVAL) {
		fprintf(stderr, "unexpected invalid-handle result: %d errno %d\n", ret, errno);
		close(fd);
		return 1;
	}

	/* Zero is the documented sentinel for the global host command. */
	memset(&args, 0, sizeof(args));
	args.feature_id = (enum dxgk_feature_id)id;
	ret = ioctl(fd, LX_ISFEATUREENABLED, &args);
	if (ret < 0) {
		perror("global feature query (check dynamic debug for host status)");
		close(fd);
		return 1;
	}

	printf("feature %#lx: version %u result %#x\n", id,
	       args.result.version, args.result.value);
	close(fd);
	return 0;
}
