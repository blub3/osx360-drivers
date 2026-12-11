/*
 * XenonStats: the control file for the AltiVec scan (DESIGN.md, 6).
 *
 * Built only by `make check`, with -faltivec on purpose, and never linked
 * into the program. The scan must find AltiVec instructions here, so that a
 * scan of the program that finds none has shown that it can find them.
 */

vector float xs_altivec_control_add(vector float a, vector float b) {
  return vec_add(a, b);
}

vector unsigned char xs_altivec_control_perm(vector unsigned char a, vector unsigned char b,
                                             vector unsigned char p) {
  return vec_perm(a, b, p);
}
