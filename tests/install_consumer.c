/* SPDX-License-Identifier: Apache-2.0 */
/* SPDX-FileCopyrightText: 2026 Tamer Osman */
/*
 * install_consumer.c - compiles against a staged `make install` tree.
 *
 * The Makefile's install-check target installs the library and every public
 * header into a temporary DESTDIR, then builds this file with only the
 * installed include directory and archive.  Including both public headers
 * here makes a missing dependency header a build failure.
 */

#include <omnidecide.h>
#include <odk_spine.h>

int main(void)
{
    odk_kernel *kernel = odk_kernel_create();
    if (kernel == NULL) {
        return 1;
    }
    odk_kernel_free(kernel);
    return 0;
}
