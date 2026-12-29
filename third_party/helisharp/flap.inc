// Adapted from HeliSharp (Apache-2.0), including local PCFS changes.
// Modified for native C++ fixed-size rotor calculations in Sim2027.
double b0b0 =
    2.0 * square(lambda_beta) / Gamma +
    (1.0 / 4.0 * powi(R0, 4) - 1.0 / 3.0 * e * powi(R0, 3) +
     square(mu_x) * (1.0 / 4.0 * square(R0) - 1.0 / 2.0 * e * R0)) *
        theta_beta -
    (1.0 / 4.0 * powi(B, 4) - 1.0 / 3.0 * e * powi(B, 3) + square(mu_x) * (1.0 / 4.0 * square(B) - 1.0 / 2.0 * e * B)) *
        theta_beta;
double b0bs = (1.0 / 3.0 * powi(R0, 3) - 1.0 / 2.0 * e * square(R0)) * mu_x * theta_beta -
              (1.0 / 3.0 * powi(B, 3) - 1.0 / 2.0 * e * square(B)) * mu_x * theta_beta;
double b0bc = mu_x * (1.0 / 4.0 * e * square(B) - 1.0 / 2.0 * B * square(e)) -
              mu_x * (1.0 / 4.0 * e * square(R0) - 1.0 / 2.0 * R0 * square(e));

double bsb0 = 2.0 * (1.0 / 3.0 * powi(R0, 3) - 1.0 / 2.0 * e * square(R0)) * mu_x * theta_beta -
              2.0 * (1.0 / 3.0 * powi(B, 3) - 1.0 / 2.0 * e * square(B)) * mu_x * theta_beta;
double bsbs =
    2.0 * (square(lambda_beta) - 1.0) / Gamma +
    (1.0 / 4.0 * powi(R0, 4) - 1.0 / 3.0 * e * powi(R0, 3) +
     3.0 / 4.0 * square(mu_x) * (1.0 / 2.0 * square(R0) - e * R0)) *
        theta_beta -
    (1.0 / 4.0 * powi(B, 4) - 1.0 / 3.0 * e * powi(B, 3) + 3.0 / 4.0 * square(mu_x) * (1.0 / 2.0 * square(B) - e * B)) *
        theta_beta;
double bsbc = -1.0 / 4.0 * square(mu_x) * (1.0 / 2.0 * square(R0) - e * R0) + 1.0 / 4.0 * powi(R0, 4) -
              2.0 / 3.0 * e * powi(R0, 3) + 1.0 / 2.0 * square(R0) * square(e) +
              1.0 / 4.0 * square(mu_x) * (1.0 / 2.0 * square(B) - e * B) - 1.0 / 4.0 * powi(B, 4) +
              2.0 / 3.0 * e * powi(B, 3) - 1.0 / 2.0 * square(B) * square(e);

double bcb0 = (1.0 / 3.0 * powi(B, 3) - 1.0 / 2.0 * e * square(B)) * mu_x -
              (1.0 / 3.0 * powi(R0, 3) - 1.0 / 2.0 * e * square(R0)) * mu_x;
double bcbs = 1.0 / 4.0 * powi(B, 4) - 2.0 / 3.0 * e * powi(B, 3) + 1.0 / 2.0 * square(B) * square(e) +
              1.0 / 4.0 * square(mu_x) * (1.0 / 4.0 * square(B) - e * B) - 1.0 / 4.0 * powi(R0, 4) +
              2.0 / 3.0 * e * powi(R0, 3) - 1.0 / 2.0 * square(R0) * square(e) -
              1.0 / 4.0 * square(mu_x) * (1.0 / 4.0 * square(R0) - e * R0);
double bcbc =
    2.0 * (square(lambda_beta) - 1.0) / Gamma -
    (1.0 / 4.0 * powi(B, 4) - 1.0 / 3.0 * e * powi(B, 3) + 1.0 / 4.0 * square(mu_x) * (1.0 / 2.0 * square(B) - e * B)) *
        theta_beta +
    (1.0 / 4.0 * powi(R0, 4) - 1.0 / 3.0 * e * powi(R0, 3) +
     1.0 / 4.0 * square(mu_x) * (1.0 / 2.0 * square(R0) - e * R0)) *
        theta_beta;

double b0t0 = 1.0 / 4.0 * powi(B, 4) - 1.0 / 3.0 * e * powi(B, 3) + 1.0 / 4.0 * square(B) * square(mu_x) -
              1.0 / 2.0 * square(mu_x) * e * B - 1.0 / 4.0 * powi(R0, 4) + 1.0 / 3.0 * e * powi(R0, 3) -
              1.0 / 4.0 * square(R0) * square(mu_x) + 1.0 / 2.0 * square(mu_x) * e * R0;
double b0ts = 1.0 / 3.0 * mu_x * powi(B, 3) - 1.0 / 2.0 * mu_x * e * square(B) - 1.0 / 3.0 * mu_x * powi(R0, 3) +
              1.0 / 2.0 * mu_x * e * square(R0);
double b0tc = 0;
double b0li = 1.0 / 3.0 * powi(B, 3) - 1.0 / 2.0 * e * square(B) - 1.0 / 3.0 * powi(R0, 3) + 1.0 / 2.0 * e * square(R0);
double b0mz = 1.0 / 3.0 * powi(B, 3) - 1.0 / 2.0 * e * square(B) - 1.0 / 3.0 * powi(R0, 3) + 1.0 / 2.0 * e * square(R0);
double b0pO = -1.0 / 12.0 * mu_x * (2.0 * powi(R0, 3) - 3.0 * e * square(R0) - 2.0 * powi(B, 3) + 3.0 * e * square(B));
double b0qO = 0;

double bst0 =
    2.0 / 3.0 * mu_x * powi(B, 3) - mu_x * e * square(B) - 2.0 / 3.0 * mu_x * powi(R0, 3) + mu_x * e * square(R0);
double bsts = 1.0 / 4.0 * powi(B, 4) - 1.0 / 3.0 * e * powi(B, 3) + 3.0 / 8.0 * square(B) * square(mu_x) -
              3.0 / 4.0 * square(mu_x) * e * B - 1.0 / 4.0 * powi(R0, 4) + 1.0 / 3.0 * e * powi(R0, 3) -
              3.0 / 8.0 * square(R0) * square(mu_x) + 3.0 / 4.0 * square(mu_x) * e * R0;
double bstc = 0;
double bsli = 1.0 / 2.0 * mu_x * square(B) - mu_x * e * B - 1.0 / 2.0 * mu_x * square(R0) + mu_x * e * R0;
double bsmz = 1.0 / 2.0 * mu_x * square(B) - mu_x * e * B - 1.0 / 2.0 * mu_x * square(R0) + mu_x * e * R0;
double bspO =
    1.0 / 4.0 * powi(B, 4) - 1.0 / 3.0 * e * powi(B, 3) - 1.0 / 4.0 * powi(R0, 4) + 1.0 / 3.0 * e * powi(R0, 3);
double bsqO = -4.0 * k2 / Gamma;

double bct0 = 0;
double bcts = 0;
double bctc = 1.0 / 4.0 * powi(B, 4) - 1.0 / 3.0 * e * powi(B, 3) + 1.0 / 8.0 * square(B) * square(mu_x) -
              1.0 / 4.0 * square(mu_x) * e * B - 1.0 / 4.0 * powi(R0, 4) + 1.0 / 3.0 * e * powi(R0, 3) -
              1.0 / 8.0 * square(R0) * square(mu_x) + 1.0 / 4.0 * square(mu_x) * e * R0;
double bcli = 1.0 / 4.0 * E_x * powi(B, 4) - 1.0 / 3.0 * E_x * e * powi(B, 3) - 1.0 / 4.0 * E_x * powi(R0, 4) +
              1.0 / 3.0 * E_x * e * powi(R0, 3);
double bcmz = 0;
double bcpO = 4.0 * k2 / Gamma;
double bcqO =
    1.0 / 4.0 * powi(B, 4) - 1.0 / 3.0 * e * powi(B, 3) - 1.0 / 4.0 * powi(R0, 4) + 1.0 / 3.0 * e * powi(R0, 3);

double b0c = 1.0 / 60.0 *
             (-15.0 * powi(R0, 4) * cl0 + 20.0 * powi(R0, 3) * cl0 * e - 15.0 * square(R0) * cl0 * square(mu_x) +
              30.0 * R0 * cl0 * square(mu_x) * e - 12.0 * powi(B, 5) * k * a + 15.0 * powi(B, 4) * k * a * e -
              10.0 * powi(B, 3) * k * a * square(mu_x) + 15.0 * square(B) * k * a * square(mu_x) * e +
              12.0 * powi(R0, 5) * k * a - 15.0 * powi(R0, 4) * k * a * e + 10.0 * powi(R0, 3) * k * a * square(mu_x) -
              15.0 * square(R0) * k * a * square(mu_x) * e + 15.0 * powi(B, 4) * cl0 - 20.0 * powi(B, 3) * cl0 * e +
              15.0 * square(B) * cl0 * square(mu_x) - 30.0 * B * cl0 * square(mu_x) * e) /
             a;
double bsc = 1.0 / 6.0 * mu_x *
             (-3.0 * powi(B, 4) * k * a + 4.0 * powi(B, 3) * k * a * e + 3.0 * powi(R0, 4) * k * a -
              4.0 * powi(R0, 3) * k * a * e + 4.0 * powi(B, 3) * cl0 - 6.0 * square(B) * cl0 * e -
              4.0 * powi(R0, 3) * cl0 + 6.0 * square(R0) * cl0 * e) /
             a;
double bcc = 0;
V rhs{b0t0 * theta_0 + b0ts * theta_sinw + b0tc * theta_cosw + b0li * lambda_i0 + b0mz * mu_z + b0pO * p_w / Omega +
          b0qO * q_w / Omega + b0c,
      bst0 *theta_0 + bsts *theta_sinw + bstc *theta_cosw + bsli *lambda_i0 + bsmz *mu_z + bspO *p_w / Omega +
          bsqO *q_w / Omega + bsc,
      bct0 *theta_0 + bcts *theta_sinw + bctc *theta_cosw + bcli *lambda_i0 + bcmz *mu_z + bcpO *p_w / Omega +
          bcqO *q_w / Omega + bcc};
