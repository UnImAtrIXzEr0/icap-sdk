/* SPDX-License-Identifier: LGPL-2.1-or-later
 * Portable codec2_math (the __EMBEDDED__ build expects CMSIS-DSP otherwise). */
#include "comp.h"
#include <stddef.h>
void codec2_dot_product_f32(float*a,float*b,size_t n,float*r){float s=0;for(size_t i=0;i<n;i++)s+=a[i]*b[i];*r=s;}
void codec2_complex_dot_product_f32(COMP*a,COMP*b,size_t n,float*re,float*im){float sr=0,si=0;for(size_t i=0;i<n;i++){sr+=a[i].real*b[i].real-a[i].imag*b[i].imag;si+=a[i].real*b[i].imag+a[i].imag*b[i].real;}*re=sr;*im=si;}
