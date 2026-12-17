/*
 * A watch of the registers d8-d15 over a call of the firmware (see pb_vfp_reserve.h for why).
 *
 *     {
 *         PbVfpGuard guard("FullUpdate");
 *         FullUpdate();
 *     }
 *
 * The registers are read before the call and after it. Changed ones are put back, so the code
 * of the firmware that called the program finds them as it left them, and the log tells which
 * call has changed which register: the first PB_VFP_TOLD times of a place with the values, the
 * rest in the counts of pbVfpReport().
 *
 * Only for code compiled with pb_vfp_reserve.h (all of the program on a reader): there the
 * compiler keeps nothing in these registers, so putting them back cannot undo a value of the
 * program. Without that header (a build for the PC) the watch does nothing.
 */
#ifndef PB_VFPGUARD_H
#define PB_VFPGUARD_H

class PbVfpGuard {
public:
    // `what`: a string that lives as long as the program, it names the place in the log and in
    // the counts; `detail`: a number for the log (the event of the firmware), -1: none
    explicit PbVfpGuard(const char * what, int detail = -1);
    ~PbVfpGuard();
private:
    PbVfpGuard(const PbVfpGuard &);
    PbVfpGuard & operator=(const PbVfpGuard &);
    unsigned long long _saved[8];
    const char * _what;
    int _detail;
};

// The counts of the run to the log, once: every watched place, its calls and how many of them
// changed a register.
void pbVfpReport();

#endif
