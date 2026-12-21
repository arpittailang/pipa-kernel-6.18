// Minimal V4L2 stateful decoder test.
//
// Decodes a PIPAFRM1 stream (see extract.py) on a Venus decoder node and
// writes the raw capture frames to an output file. Follows the stateful
// decoder sequence from the V4L2 docs:
//   S_FMT(OUTPUT) -> REQBUFS(OUTPUT) -> SUBSCRIBE SOURCE_CHANGE ->
//   STREAMON(OUTPUT) -> feed -> SOURCE_CHANGE -> G_FMT(CAPTURE) ->
//   REQBUFS(CAPTURE) -> STREAMON(CAPTURE) -> dequeue frames.
//
// Usage: v4l2dec <node> <vp9|hevc|h264> <width> <height> <frames> <out>
#include <errno.h>
#include <fcntl.h>
#include <linux/videodev2.h>
#include <poll.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>

#define OUT_BUFS 8
#define MAX_CAP_BUFS 32
#define MAX_TIMEOUTS 10
#define POLL_MS 2000

struct mplane_buf {
    void *addr;
    size_t len;
};

static int xioctl(int fd, unsigned long req, void *arg) {
    int r;
    do {
        r = ioctl(fd, req, arg);
    } while (r == -1 && errno == EINTR);
    return r;
}

static uint32_t read_u32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

struct frame {
    const uint8_t *data;
    uint32_t size;
    uint32_t key;
};

static int qbuf_out(int fd, int idx, const struct frame *f, uint32_t ts) {
    struct v4l2_plane planes[1];
    struct v4l2_buffer b;
    memset(&b, 0, sizeof(b));
    memset(planes, 0, sizeof(planes));
    b.type = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE;
    b.memory = V4L2_MEMORY_MMAP;
    b.index = idx;
    b.length = 1;
    b.timestamp.tv_sec = 0;
    b.timestamp.tv_usec = ts;
    b.m.planes = planes;
    if (f) {
        planes[0].bytesused = f->size;
        if (f->key) b.flags |= V4L2_BUF_FLAG_KEYFRAME;
    }
    return xioctl(fd, VIDIOC_QBUF, &b);
}

static int qbuf_cap(int fd, int idx) {
    struct v4l2_plane planes[1];
    struct v4l2_buffer b;
    memset(&b, 0, sizeof(b));
    memset(planes, 0, sizeof(planes));
    b.type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE;
    b.memory = V4L2_MEMORY_MMAP;
    b.index = idx;
    b.length = 1;
    b.m.planes = planes;
    return xioctl(fd, VIDIOC_QBUF, &b);
}

static int stream(int fd, int type, int on) {
    return xioctl(fd, on ? VIDIOC_STREAMON : VIDIOC_STREAMOFF, &type);
}

int main(int argc, char **argv) {
    if (argc != 7) {
        fprintf(stderr, "usage: %s <node> <vp9|hevc|h264> <w> <h> <frames> <out>\n",
                argv[0]);
        return 2;
    }
    const char *node = argv[1];
    uint32_t pixfmt = V4L2_PIX_FMT_VP9;
    if (!strcmp(argv[2], "hevc")) pixfmt = V4L2_PIX_FMT_HEVC;
    else if (!strcmp(argv[2], "h264")) pixfmt = V4L2_PIX_FMT_H264;
    else if (strcmp(argv[2], "vp9")) {
        fprintf(stderr, "unknown codec %s\n", argv[2]);
        return 2;
    }
    uint32_t width = (uint32_t)atoi(argv[3]);
    uint32_t height = (uint32_t)atoi(argv[4]);

    FILE *fin = fopen(argv[5], "rb");
    if (!fin) { perror("frames open"); return 1; }
    fseek(fin, 0, SEEK_END);
    long flen = ftell(fin);
    fseek(fin, 0, SEEK_SET);
    uint8_t *fbuf = malloc((size_t)flen);
    if (fread(fbuf, 1, (size_t)flen, fin) != (size_t)flen) {
        fprintf(stderr, "short read\n");
        return 1;
    }
    fclose(fin);
    if (flen < 8 || memcmp(fbuf, "PIPAFRM1", 8)) {
        fprintf(stderr, "bad frames magic\n");
        return 1;
    }
    struct frame *frames = NULL;
    int nframes = 0, cap_frames = 0;
    long pos = 8;
    while (pos + 8 <= flen) {
        uint32_t sz = read_u32(fbuf + pos);
        uint32_t key = read_u32(fbuf + pos + 4);
        pos += 8;
        if (pos + sz > flen) break;
        if (nframes == cap_frames) {
            cap_frames = cap_frames ? cap_frames * 2 : 256;
            frames = realloc(frames, (size_t)cap_frames * sizeof(*frames));
        }
        frames[nframes].data = fbuf + pos;
        frames[nframes].size = sz;
        frames[nframes].key = key;
        nframes++;
        pos += sz;
    }
    printf("input: %d access units (%ld bytes), %ux%u\n", nframes, flen, width,
           height);

    FILE *fout = fopen(argv[6], "wb");
    if (!fout) { perror("out open"); return 1; }

    int fd = open(node, O_RDWR | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) { perror("open video node"); return 1; }

    struct v4l2_capability cap;
    memset(&cap, 0, sizeof(cap));
    if (xioctl(fd, VIDIOC_QUERYCAP, &cap)) { perror("QUERYCAP"); return 1; }
    printf("QUERYCAP: driver=%s card=%s caps=0x%08x\n", cap.driver, cap.card,
           cap.capabilities);

    struct v4l2_format fmt;
    memset(&fmt, 0, sizeof(fmt));
    fmt.type = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE;
    fmt.fmt.pix_mp.width = width;
    fmt.fmt.pix_mp.height = height;
    fmt.fmt.pix_mp.pixelformat = pixfmt;
    fmt.fmt.pix_mp.num_planes = 1;
    fmt.fmt.pix_mp.plane_fmt[0].sizeimage = 0;
    if (xioctl(fd, VIDIOC_S_FMT, &fmt)) { perror("S_FMT OUTPUT"); return 1; }
    printf("S_FMT OUTPUT -> %ux%u fmt=%4.4s sizeimage=%u planes=%u\n",
           fmt.fmt.pix_mp.width, fmt.fmt.pix_mp.height,
           (const char *)&fmt.fmt.pix_mp.pixelformat,
           fmt.fmt.pix_mp.plane_fmt[0].sizeimage, fmt.fmt.pix_mp.num_planes);

    struct v4l2_control octl;
    memset(&octl, 0, sizeof(octl));
    octl.id = V4L2_CID_MIN_BUFFERS_FOR_OUTPUT;
    uint32_t out_bufs = OUT_BUFS;
    if (!xioctl(fd, VIDIOC_G_CTRL, &octl) && octl.value > (int)out_bufs)
        out_bufs = (uint32_t)octl.value;
    printf("MIN_BUFFERS_FOR_OUTPUT=%u -> using %u\n", octl.value, out_bufs);

    struct v4l2_requestbuffers rb;
    memset(&rb, 0, sizeof(rb));
    rb.count = out_bufs;
    rb.type = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE;
    rb.memory = V4L2_MEMORY_MMAP;
    if (xioctl(fd, VIDIOC_REQBUFS, &rb)) { perror("REQBUFS OUTPUT"); return 1; }
    printf("REQBUFS OUTPUT -> count=%u\n", rb.count);
    struct mplane_buf *obuf = calloc(rb.count, sizeof(*obuf));
    for (unsigned i = 0; i < rb.count; i++) {
        struct v4l2_plane planes[1];
        struct v4l2_buffer b;
        memset(&b, 0, sizeof(b));
        memset(planes, 0, sizeof(planes));
        b.type = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE;
        b.memory = V4L2_MEMORY_MMAP;
        b.index = i;
        b.length = 1;
        b.m.planes = planes;
        if (xioctl(fd, VIDIOC_QUERYBUF, &b)) { perror("QUERYBUF OUTPUT"); return 1; }
        obuf[i].len = planes[0].length;
        obuf[i].addr = mmap(NULL, obuf[i].len, PROT_READ | PROT_WRITE,
                           MAP_SHARED, fd, planes[0].m.mem_offset);
        if (obuf[i].addr == MAP_FAILED) { perror("mmap OUTPUT"); return 1; }
    }

    struct v4l2_event_subscription sub;
    memset(&sub, 0, sizeof(sub));
    sub.type = V4L2_EVENT_SOURCE_CHANGE;
    if (xioctl(fd, VIDIOC_SUBSCRIBE_EVENT, &sub)) {
        perror("SUBSCRIBE SOURCE_CHANGE");
        return 1;
    }

    int next_in = 0;
    int eos_queued = 0;
    for (unsigned i = 0; i < rb.count && next_in < nframes; i++) {
        struct frame *f = &frames[next_in];
        if (f->size > obuf[i].len) {
            fprintf(stderr, "AU %d too large (%u > %zu)\n", next_in, f->size,
                    obuf[i].len);
            return 1;
        }
        memcpy(obuf[i].addr, f->data, f->size);
        if (qbuf_out(fd, i, f, (uint32_t)next_in)) { perror("QBUF OUTPUT"); return 1; }
        next_in++;
    }
    int type = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE;
    if (stream(fd, type, 1)) { perror("STREAMON OUTPUT"); return 1; }
    printf("STREAMON OUTPUT ok, %d AUs queued\n", next_in);

    int cap_started = 0;
    unsigned cap_count = 0;
    struct mplane_buf cbuf[MAX_CAP_BUFS];
    uint32_t cap_sizeimage = 0, cap_bytesperline = 0, cap_w = 0, cap_h = 0,
             cap_fmt = 0;
    long long written = 0;
    int decoded = 0, last_seen = 0, timeouts = 0;

    while (!last_seen) {
        struct pollfd pfd = {.fd = fd, .events = POLLIN | POLLOUT | POLLPRI};
        int pr = poll(&pfd, 1, POLL_MS);
        if (pr < 0) {
            if (errno == EINTR) continue;
            perror("poll");
            break;
        }
        if (pr == 0) {
            printf("poll timeout (in=%d/%d eos=%d cap=%d decoded=%d)\n", next_in,
                   nframes, eos_queued, cap_started, decoded);
            if (++timeouts >= MAX_TIMEOUTS) {
                printf("RESULT: TIMEOUT\n");
                break;
            }
            continue;
        }
        timeouts = 0;

        struct v4l2_event ev;
        while (!xioctl(fd, VIDIOC_DQEVENT, &ev)) {
            if (ev.type == V4L2_EVENT_SOURCE_CHANGE) {
                printf("EVENT SOURCE_CHANGE changes=0x%x (cap_started=%d)\n",
                       ev.u.src_change.changes, cap_started);
                if (!cap_started) {
                    struct v4l2_format cf;
                    memset(&cf, 0, sizeof(cf));
                    cf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE;
                    if (xioctl(fd, VIDIOC_G_FMT, &cf)) {
                        perror("G_FMT CAPTURE");
                        goto out;
                    }
                    cap_w = cf.fmt.pix_mp.width;
                    cap_h = cf.fmt.pix_mp.height;
                    cap_fmt = cf.fmt.pix_mp.pixelformat;
                    cap_sizeimage = cf.fmt.pix_mp.plane_fmt[0].sizeimage;
                    cap_bytesperline = cf.fmt.pix_mp.plane_fmt[0].bytesperline;
                    printf("G_FMT CAPTURE -> %ux%u fmt=%4.4s sizeimage=%u bpl=%u "
                           "planes=%u\n",
                           cap_w, cap_h, (const char *)&cap_fmt, cap_sizeimage,
                           cap_bytesperline, cf.fmt.pix_mp.num_planes);

                    struct v4l2_control ctl;
                    memset(&ctl, 0, sizeof(ctl));
                    ctl.id = V4L2_CID_MIN_BUFFERS_FOR_CAPTURE;
                    uint32_t minbuf = 4;
                    if (!xioctl(fd, VIDIOC_G_CTRL, &ctl)) {
                        minbuf = (uint32_t)ctl.value;
                    } else {
                        printf("G_CTRL MIN_BUFFERS_FOR_CAPTURE failed: %s\n",
                               strerror(errno));
                    }
                    printf("MIN_BUFFERS_FOR_CAPTURE=%u\n", minbuf);

                    struct v4l2_requestbuffers crb;
                    memset(&crb, 0, sizeof(crb));
                    crb.count = minbuf;
                    crb.type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE;
                    crb.memory = V4L2_MEMORY_MMAP;
                    if (xioctl(fd, VIDIOC_REQBUFS, &crb)) {
                        perror("REQBUFS CAPTURE");
                        goto out;
                    }
                    printf("REQBUFS CAPTURE -> count=%u\n", crb.count);
                    cap_count = crb.count;
                    if (cap_count > MAX_CAP_BUFS) cap_count = MAX_CAP_BUFS;
                    for (unsigned i = 0; i < cap_count; i++) {
                        struct v4l2_plane planes[1];
                        struct v4l2_buffer b;
                        memset(&b, 0, sizeof(b));
                        memset(planes, 0, sizeof(planes));
                        b.type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE;
                        b.memory = V4L2_MEMORY_MMAP;
                        b.index = i;
                        b.length = 1;
                        b.m.planes = planes;
                        if (xioctl(fd, VIDIOC_QUERYBUF, &b)) {
                            perror("QUERYBUF CAPTURE");
                            goto out;
                        }
                        cbuf[i].len = planes[0].length;
                        cbuf[i].addr = mmap(NULL, cbuf[i].len,
                                           PROT_READ | PROT_WRITE, MAP_SHARED,
                                           fd, planes[0].m.mem_offset);
                        if (cbuf[i].addr == MAP_FAILED) {
                            perror("mmap CAPTURE");
                            goto out;
                        }
                        if (qbuf_cap(fd, i)) {
                            perror("QBUF CAPTURE");
                            goto out;
                        }
                    }
                    type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE;
                    if (stream(fd, type, 1)) {
                        perror("STREAMON CAPTURE");
                        goto out;
                    }
                    cap_started = 1;
                    printf("STREAMON CAPTURE ok\n");
                } else {
                    printf("mid-stream resolution change (not handled)\n");
                }
            }
        }

        for (;;) {
            struct v4l2_plane planes[1];
            struct v4l2_buffer b;
            memset(&b, 0, sizeof(b));
            memset(planes, 0, sizeof(planes));
            b.type = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE;
            b.memory = V4L2_MEMORY_MMAP;
            b.length = 1;
            b.m.planes = planes;
            if (xioctl(fd, VIDIOC_DQBUF, &b)) {
                if (errno != EAGAIN) perror("DQBUF OUTPUT");
                break;
            }
            int idx = (int)b.index;
            if (b.flags & V4L2_BUF_FLAG_ERROR)
                printf("output buffer %d ERROR flag (ts=%u)\n", idx, (unsigned)b.timestamp.tv_usec);
            if (next_in < nframes) {
                struct frame *f = &frames[next_in];
                if (f->size <= obuf[idx].len) {
                    memcpy(obuf[idx].addr, f->data, f->size);
                    if (qbuf_out(fd, idx, f, (uint32_t)next_in)) {
                        perror("QBUF OUTPUT (refill)");
                        goto out;
                    }
                    next_in++;
                } else {
                    printf("AU %d too large\n", next_in);
                    next_in++;
                    if (qbuf_out(fd, idx, NULL, 0)) { perror("QBUF OUTPUT (skip)"); goto out; }
                }
            } else if (!eos_queued) {
                if (qbuf_out(fd, idx, NULL, 0)) { perror("QBUF OUTPUT (eos)"); goto out; }
                eos_queued = 1;
                printf("EOS queued\n");
            }
        }

        if (cap_started) {
            for (;;) {
                struct v4l2_plane planes[1];
                struct v4l2_buffer b;
                memset(&b, 0, sizeof(b));
                memset(planes, 0, sizeof(planes));
                b.type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE;
                b.memory = V4L2_MEMORY_MMAP;
                b.length = 1;
                b.m.planes = planes;
                if (xioctl(fd, VIDIOC_DQBUF, &b)) {
                    if (errno != EAGAIN) perror("DQBUF CAPTURE");
                    break;
                }
                if (b.flags & V4L2_BUF_FLAG_ERROR) printf("capture buffer ERROR flag\n");
                if (decoded < 20)
                    printf("capture[%d] idx=%u ts=%u bytesused=%u flags=0x%x\n",
                           decoded, b.index, (unsigned)b.timestamp.tv_usec,
                           planes[0].bytesused, b.flags);
                size_t off = planes[0].data_offset;
                size_t used = planes[0].bytesused;
                if (off + used <= cbuf[b.index].len && used) {
                    fwrite((uint8_t *)cbuf[b.index].addr + off, 1, used, fout);
                    written += used;
                }
                decoded++;
                if (b.flags & V4L2_BUF_FLAG_LAST) {
                    printf("capture LAST buffer\n");
                    last_seen = 1;
                } else if (qbuf_cap(fd, (int)b.index)) {
                    perror("QBUF CAPTURE (requeue)");
                    goto out;
                }
            }
        }
    }

out:
    if (cap_started) {
        type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE;
        stream(fd, type, 0);
    }
    type = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE;
    stream(fd, type, 0);
    printf("RESULT: decoded=%d written=%lld bytes captured=%ux%u %4.4s\n",
           decoded, written, cap_w, cap_h, (const char *)&cap_fmt);
    fflush(fout);
    fclose(fout);
    close(fd);
    return decoded > 0 ? 0 : 1;
}
