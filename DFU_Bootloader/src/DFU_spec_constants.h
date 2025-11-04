#ifndef DFU_CONSTANTS_H
#define DFU_CONSTANTS_H

#ifdef __cplusplus
extern "C" {
#endif


/* DFU Request Types */
#define DFU_DETACH        0
#define DFU_DNLOAD        1
#define DFU_UPLOAD        2
#define DFU_GETSTATUS     3
#define DFU_CLRSTATUS     4
#define DFU_GETSTATE      5
#define DFU_ABORT         6

/*
 * DFU commands
 */
#define DFU_DETACH      0
#define DFU_DNLOAD      1
#define DFU_UPLOAD      2
#define DFU_GETSTATUS   3
#define DFU_CLRSTATUS   4
#define DFU_GETSTATE    5
#define DFU_ABORT       6


#ifdef __cplusplus
}
#endif

#endif /* DFU_CONSTANTS_H */
