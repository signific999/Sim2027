// Adapted from HeliSharp (Apache-2.0), including local PCFS changes.
// Modified for native C++ fixed-size rotor calculations in Sim2027.
double CQ =
    1 / 96.0 * sigma *
    (6.0 * powi(R0, 4) * a * theta_cosw * powi(Omega, 2) * lambda_i0 * E_x -
     16.0 * powi(B, 3) * a * powi(Omega, 2) * beta_sinw * e * lambda_i0 * E_x -
     12.0 * powi(R0, 4) * a * k * powi(Omega, 2) * mu_z - 12.0 * powi(B, 4) * a * p_w * Omega * beta_cosw +
     12.0 * powi(B, 4) * a * powi(Omega, 2) * beta_sinw * lambda_i0 * E_x -
     8.0 * powi(B, 3) * cl0 * Omega * mu_x * p_w + 8.0 * powi(B, 3) * a * theta_cosw * powi(Omega, 2) * mu_x * beta_0 -
     24.0 * powi(B, 2) * a * powi(lambda_i0, 2) * powi(Omega, 2) + 8.0 * powi(R0, 3) * cl0 * Omega * mu_x * p_w +
     16.0 * powi(R0, 3) * a * theta_beta * powi(Omega, 2) * beta_0 * mu_z +
     8.0 * powi(R0, 3) * a * theta_0 * Omega * mu_x * p_w -
     16.0 * powi(R0, 3) * a * powi(Omega, 2) * powi(beta_cosw, 2) * e -
     16.0 * powi(B, 3) * a * q_w * Omega * beta_sinw * e - 12.0 * powi(R0, 4) * a * q_w * Omega * beta_sinw -
     6.0 * powi(B, 4) * a * theta_beta * Omega * beta_sinw * p_w -
     12.0 * powi(B, 4) * a * q_w * lambda_i0 * Omega * E_x -
     16.0 * powi(B, 3) * a * theta_beta * powi(Omega, 2) * beta_0 * lambda_i0 +
     12.0 * powi(B, 4) * a * k * powi(Omega, 2) * mu_z -
     8.0 * powi(R0, 3) * a * theta_cosw * powi(Omega, 2) * mu_x * beta_0 -
     16.0 * powi(B, 3) * cl0 * powi(Omega, 2) * lambda_i0 -
     24.0 * powi(R0, 2) * a * powi(Omega, 2) * beta_sinw * e * mu_x * beta_0 -
     6.0 * powi(B, 4) * a * powi(Omega, 2) * powi(beta_cosw, 2) +
     6.0 * powi(R0, 4) * a * theta_sinw * powi(Omega, 2) * beta_cosw +
     3.0 * powi(B, 2) * a * theta_cosw * powi(Omega, 2) * powi(mu_x, 2) * beta_sinw +
     6.0 * powi(R0, 4) * a * powi(Omega, 2) * powi(beta_sinw, 2) -
     8.0 * powi(R0, 3) * a * theta_beta * powi(Omega, 2) * beta_0 * mu_x * beta_cosw +
     12.0 * powi(R0, 2) * a * theta_sinw * powi(Omega, 2) * mu_x * lambda_i0 -
     12.0 * powi(B, 2) * a * theta_sinw * powi(Omega, 2) * mu_x * lambda_i0 -
     12.0 * powi(R0, 4) * a * powi(Omega, 2) * beta_sinw * lambda_i0 * E_x +
     16.0 * powi(R0, 3) * a * powi(Omega, 2) * beta_sinw * e * lambda_i0 * E_x +
     12.0 * powi(B, 2) * a * theta_0 * powi(Omega, 2) * mu_x * beta_cosw * e -
     16.0 * powi(R0, 3) * a * q_w * mu_x * Omega * beta_0 -
     16.0 * powi(B, 3) * a * theta_beta * powi(Omega, 2) * beta_0 * mu_z +
     12.0 * powi(B, 4) * a * q_w * Omega * beta_sinw -
     8.0 * powi(B, 3) * a * k * powi(Omega, 2) * mu_x * beta_cosw * e - 6.0 * powi(R0, 4) * a * k * Omega * mu_x * p_w +
     16.0 * powi(B, 3) * a * powi(Omega, 2) * powi(beta_sinw, 2) * e -
     6.0 * powi(B, 4) * a * theta_beta * Omega * beta_cosw * q_w +
     12.0 * powi(R0, 2) * a * theta_sinw * powi(Omega, 2) * mu_x * mu_z -
     6.0 * powi(B, 4) * a * theta_sinw * Omega * p_w +
     9.0 * powi(R0, 2) * a * powi(mu_x, 2) * powi(Omega, 2) * powi(beta_cosw, 2) +
     6.0 * powi(R0, 4) * a * theta_beta * Omega * beta_sinw * p_w -
     3.0 * powi(R0, 2) * a * theta_cosw * powi(Omega, 2) * powi(mu_x, 2) * beta_sinw -
     3.0 * powi(B, 2) * a * powi(mu_x, 2) * powi(Omega, 2) * powi(beta_sinw, 2) -
     12.0 * powi(R0, 2) * cd0 * powi(Omega, 2) * powi(mu_x, 2) + 16.0 * powi(R0, 3) * cl0 * powi(Omega, 2) * mu_z -
     8.0 * powi(B, 3) * a * theta_cosw * powi(Omega, 2) * beta_sinw * e -
     12.0 * powi(B, 2) * a * theta_beta * powi(Omega, 2) * beta_sinw * mu_x * mu_z +
     16.0 * powi(B, 3) * a * powi(Omega, 2) * powi(beta_cosw, 2) * e -
     6.0 * powi(R0, 4) * a * theta_cosw * powi(Omega, 2) * beta_sinw -
     12.0 * powi(B, 2) * a * powi(Omega, 2) * powi(beta_cosw, 2) * powi(e, 2) -
     3.0 * powi(R0, 2) * a * theta_sinw * powi(Omega, 2) * powi(mu_x, 2) * beta_cosw +
     6.0 * powi(R0, 4) * a * theta_cosw * Omega * q_w -
     12.0 * powi(R0, 2) * cl0 * powi(Omega, 2) * mu_x * beta_cosw * e +
     24.0 * powi(B, 2) * a * mu_z * powi(Omega, 2) * mu_x * beta_cosw +
     12.0 * powi(R0, 2) * a * powi(Omega, 2) * powi(beta_sinw, 2) * powi(e, 2) +
     12.0 * powi(R0, 4) * a * p_w * Omega * beta_cosw +
     8.0 * powi(R0, 3) * a * k * powi(Omega, 2) * mu_x * beta_cosw * e +
     6.0 * powi(B, 2) * a * theta_beta * powi(Omega, 2) * beta_sinw * powi(mu_x, 2) * beta_cosw +
     3.0 * powi(B, 2) * a * theta_sinw * powi(Omega, 2) * powi(mu_x, 2) * beta_cosw +
     12.0 * powi(B, 2) * cl0 * powi(Omega, 2) * mu_x * beta_cosw * e +
     6.0 * powi(R0, 4) * a * theta_sinw * Omega * p_w + 6.0 * powi(R0, 4) * a * theta_beta * Omega * beta_cosw * q_w -
     16.0 * powi(R0, 3) * a * powi(Omega, 2) * powi(beta_sinw, 2) * e +
     12.0 * powi(B, 2) * cd0 * powi(Omega, 2) * powi(mu_x, 2) + 6.0 * powi(R0, 4) * a * powi(p_w, 2) +
     6.0 * powi(R0, 4) * a * powi(q_w, 2) - 24.0 * powi(B, 2) * a * powi(mu_z, 2) * powi(Omega, 2) -
     12.0 * powi(B, 2) * a * theta_sinw * powi(Omega, 2) * mu_x * mu_z -
     9.0 * powi(B, 2) * a * powi(mu_x, 2) * powi(Omega, 2) * powi(beta_cosw, 2) +
     6.0 * powi(R0, 4) * a * powi(Omega, 2) * powi(beta_cosw, 2) +
     6.0 * powi(B, 4) * a * theta_cosw * powi(Omega, 2) * beta_sinw +
     8.0 * powi(R0, 3) * a * theta_cosw * powi(Omega, 2) * beta_sinw * e -
     24.0 * powi(R0, 2) * a * mu_z * powi(Omega, 2) * mu_x * beta_cosw -
     16.0 * powi(B, 3) * cl0 * powi(Omega, 2) * mu_z -
     8.0 * powi(R0, 3) * a * theta_sinw * powi(Omega, 2) * beta_cosw * e -
     6.0 * powi(R0, 2) * a * theta_beta * powi(Omega, 2) * beta_sinw * powi(mu_x, 2) * beta_cosw +
     16.0 * powi(R0, 3) * a * q_w * Omega * beta_sinw * e - 6.0 * powi(B, 4) * a * powi(Omega, 2) * powi(beta_sinw, 2) +
     12.0 * powi(R0, 2) * a * powi(Omega, 2) * powi(beta_cosw, 2) * powi(e, 2) +
     12.0 * powi(R0, 2) * a * theta_beta * powi(Omega, 2) * beta_sinw * mu_x * mu_z +
     12.0 * powi(B, 4) * cd0 * powi(Omega, 2) + 6.0 * powi(B, 4) * a * k * Omega * mu_x * p_w -
     6.0 * powi(B, 4) * a * powi(q_w, 2) - 6.0 * powi(B, 4) * a * powi(p_w, 2) +
     24.0 * powi(R0, 2) * a * powi(mu_z, 2) * powi(Omega, 2) - 12.0 * powi(R0, 4) * cd0 * powi(Omega, 2) -
     6.0 * powi(B, 4) * a * powi(lambda_i0, 2) * powi(Omega, 2) * powi(E_x, 2) -
     6.0 * powi(B, 4) * a * theta_sinw * powi(Omega, 2) * beta_cosw +
     3.0 * powi(R0, 2) * a * powi(mu_x, 2) * powi(Omega, 2) * powi(beta_sinw, 2) +
     8.0 * powi(B, 3) * a * theta_sinw * powi(Omega, 2) * beta_cosw * e +
     16.0 * powi(R0, 3) * a * theta_0 * powi(Omega, 2) * lambda_i0 +
     16.0 * powi(R0, 3) * a * theta_beta * powi(Omega, 2) * beta_0 * lambda_i0 -
     16.0 * powi(B, 3) * a * theta_0 * powi(Omega, 2) * mu_z - 12.0 * powi(R0, 4) * a * k * powi(Omega, 2) * lambda_i0 -
     16.0 * powi(R0, 3) * a * mu_x * powi(Omega, 2) * beta_0 * lambda_i0 * E_x +
     12.0 * powi(R0, 2) * a * powi(mu_x, 2) * powi(Omega, 2) * powi(beta_0, 2) +
     16.0 * powi(R0, 3) * cl0 * powi(Omega, 2) * lambda_i0 +
     24.0 * powi(B, 2) * a * powi(Omega, 2) * beta_sinw * e * mu_x * beta_0 +
     24.0 * powi(R0, 2) * a * powi(lambda_i0, 2) * powi(Omega, 2) +
     6.0 * powi(R0, 4) * a * theta_beta * powi(Omega, 2) * beta_cosw * lambda_i0 * E_x +
     8.0 * powi(R0, 3) * a * theta_beta * Omega * beta_0 * mu_x * p_w +
     6.0 * powi(R0, 4) * a * powi(lambda_i0, 2) * powi(Omega, 2) * powi(E_x, 2) +
     16.0 * powi(B, 3) * a * mu_x * powi(Omega, 2) * beta_0 * lambda_i0 * E_x -
     8.0 * powi(B, 3) * a * theta_beta * Omega * beta_0 * mu_x * p_w +
     16.0 * powi(R0, 3) * a * theta_0 * powi(Omega, 2) * mu_z +
     48.0 * powi(R0, 2) * a * lambda_i0 * powi(Omega, 2) * mu_z -
     16.0 * powi(B, 3) * a * theta_0 * powi(Omega, 2) * lambda_i0 +
     24.0 * powi(B, 2) * a * lambda_i0 * powi(Omega, 2) * mu_x * beta_cosw +
     16.0 * powi(B, 3) * a * p_w * Omega * beta_cosw * e - 16.0 * powi(R0, 3) * a * p_w * Omega * beta_cosw * e -
     6.0 * powi(B, 4) * a * theta_cosw * Omega * q_w -
     12.0 * powi(B, 2) * a * powi(Omega, 2) * powi(beta_sinw, 2) * powi(e, 2) +
     12.0 * powi(B, 4) * a * k * powi(Omega, 2) * lambda_i0 -
     48.0 * powi(B, 2) * a * lambda_i0 * powi(Omega, 2) * mu_z -
     24.0 * powi(R0, 2) * a * lambda_i0 * powi(Omega, 2) * mu_x * beta_cosw -
     12.0 * powi(B, 2) * a * powi(mu_x, 2) * powi(Omega, 2) * powi(beta_0, 2) -
     12.0 * powi(B, 2) * a * theta_beta * powi(Omega, 2) * beta_sinw * mu_x * lambda_i0 +
     12.0 * powi(B, 2) * a * theta_beta * powi(Omega, 2) * beta_0 * mu_x * beta_cosw * e -
     16.0 * powi(B, 3) * a * powi(Omega, 2) * beta_sinw * mu_x * beta_0 +
     12.0 * powi(R0, 2) * a * theta_beta * powi(Omega, 2) * beta_sinw * mu_x * lambda_i0 -
     6.0 * powi(B, 4) * a * theta_beta * powi(Omega, 2) * beta_cosw * lambda_i0 * E_x +
     8.0 * powi(B, 3) * a * theta_beta * powi(Omega, 2) * beta_0 * mu_x * beta_cosw -
     8.0 * powi(B, 3) * a * theta_0 * Omega * mu_x * p_w -
     12.0 * powi(R0, 2) * a * theta_0 * powi(Omega, 2) * mu_x * beta_cosw * e +
     16.0 * powi(B, 3) * a * q_w * mu_x * Omega * beta_0 + 12.0 * powi(R0, 4) * a * q_w * lambda_i0 * Omega * E_x +
     16.0 * powi(R0, 3) * a * powi(Omega, 2) * beta_sinw * mu_x * beta_0 -
     6.0 * powi(B, 4) * a * theta_cosw * powi(Omega, 2) * lambda_i0 * E_x -
     12.0 * powi(R0, 2) * a * theta_beta * powi(Omega, 2) * beta_0 * mu_x * beta_cosw * e) /
    powi(Omega, 2);
double CH =
    -1.0 / 96.0 * sigma *
    (6.0 * a * theta_cosw * Omega * mu_x * beta_sinw * e * B +
     9.0 * a * theta_beta * beta_sinw * mu_x * powi(B, 2) * p_w - 12.0 * a * theta_sinw * Omega * powi(R0, 2) * mu_z -
     24.0 * a * theta_0 * Omega * mu_x * lambda_i0 * R0 + 12.0 * a * theta_sinw * Omega * powi(B, 2) * lambda_i0 +
     24.0 * a * lambda_i0 * Omega * beta_cosw * powi(B, 2) +
     3.0 * a * theta_cosw * Omega * mu_x * lambda_i0 * E_x * powi(B, 2) +
     6.0 * a * theta_0 * Omega * powi(mu_x, 2) * beta_cosw * R0 -
     6.0 * a * lambda_i0 * Omega * E_x * powi(B, 2) * mu_x * beta_sinw +
     3.0 * a * k * powi(B, 2) * Omega * powi(mu_x, 2) * beta_cosw -
     6.0 * a * theta_sinw * Omega * powi(R0, 2) * mu_x * beta_cosw - 24.0 * cd0 * Omega * powi(B, 2) * mu_x -
     6.0 * a * mu_x * Omega * powi(beta_cosw, 2) * powi(B, 2) +
     3.0 * a * theta_beta * beta_cosw * mu_x * powi(B, 2) * q_w +
     6.0 * a * Omega * powi(beta_sinw, 2) * powi(B, 2) * mu_x -
     24.0 * a * theta_beta * Omega * beta_0 * mu_x * lambda_i0 * R0 +
     6.0 * a * mu_x * Omega * powi(beta_cosw, 2) * powi(R0, 2) +
     18.0 * a * theta_sinw * Omega * mu_x * beta_cosw * e * R0 - 12.0 * cl0 * Omega * powi(B, 2) * beta_cosw * e -
     12.0 * a * k * powi(B, 2) * Omega * mu_x * mu_z + 12.0 * a * theta_beta * Omega * beta_sinw * powi(B, 2) * mu_z +
     8.0 * a * theta_0 * powi(B, 3) * p_w - 6.0 * a * k * powi(B, 4) * Omega * beta_cosw +
     24.0 * cl0 * Omega * mu_x * mu_z * B + 8.0 * cl0 * powi(B, 3) * p_w -
     12.0 * a * theta_beta * Omega * beta_sinw * powi(R0, 2) * mu_z +
     12.0 * a * theta_beta * Omega * beta_cosw * mu_x * beta_sinw * e * R0 -
     6.0 * a * theta_cosw * Omega * mu_x * beta_sinw * e * R0 - 6.0 * cl0 * Omega * powi(mu_x, 2) * beta_cosw * B -
     3.0 * a * k * powi(R0, 2) * Omega * powi(mu_x, 2) * beta_cosw + 6.0 * a * powi(R0, 2) * p_w * mu_x * beta_cosw +
     24.0 * a * mu_z * Omega * beta_cosw * powi(B, 2) - 8.0 * cl0 * powi(R0, 3) * p_w +
     12.0 * a * theta_beta * Omega * beta_sinw * powi(B, 2) * lambda_i0 -
     6.0 * a * theta_0 * Omega * powi(mu_x, 2) * beta_cosw * B -
     3.0 * a * theta_cosw * Omega * mu_x * lambda_i0 * E_x * powi(R0, 2) +
     24.0 * a * theta_0 * Omega * mu_x * lambda_i0 * B -
     12.0 * a * theta_beta * Omega * beta_0 * powi(B, 2) * beta_cosw * e +
     12.0 * a * theta_sinw * Omega * powi(B, 2) * mu_z + 24.0 * cd0 * Omega * powi(R0, 2) * mu_x -
     24.0 * a * lambda_i0 * Omega * beta_cosw * powi(R0, 2) +
     8.0 * a * theta_beta * Omega * beta_0 * powi(B, 3) * beta_cosw +
     12.0 * a * k * powi(R0, 2) * Omega * mu_x * lambda_i0 - 24.0 * cl0 * Omega * mu_x * lambda_i0 * R0 +
     24.0 * a * theta_beta * Omega * beta_0 * mu_x * mu_z * B -
     12.0 * a * theta_beta * Omega * beta_cosw * powi(mu_x, 2) * beta_0 * B + 24.0 * a * mu_z * powi(B, 2) * p_w +
     3.0 * a * theta_cosw * mu_x * powi(B, 2) * q_w + 9.0 * a * theta_sinw * mu_x * powi(B, 2) * p_w +
     12.0 * cl0 * Omega * powi(R0, 2) * beta_cosw * e - 8.0 * a * k * powi(R0, 3) * Omega * beta_cosw * e -
     12.0 * a * theta_beta * Omega * beta_sinw * mu_x * beta_cosw * e * B -
     12.0 * a * Omega * powi(beta_cosw, 2) * e * mu_x * R0 + 12.0 * a * Omega * powi(beta_sinw, 2) * e * mu_x * R0 -
     3.0 * a * theta_beta * Omega * beta_cosw * mu_x * lambda_i0 * E_x * powi(R0, 2) -
     12.0 * a * theta_0 * Omega * powi(B, 2) * beta_cosw * e + 24.0 * cl0 * Omega * mu_x * lambda_i0 * B +
     24.0 * a * theta_0 * Omega * mu_x * mu_z * B - 6.0 * a * theta_cosw * Omega * powi(mu_x, 2) * beta_0 * B -
     8.0 * a * theta_0 * powi(R0, 3) * p_w + 6.0 * a * theta_cosw * Omega * powi(mu_x, 2) * beta_0 * R0 -
     24.0 * a * theta_beta * Omega * beta_0 * mu_x * mu_z * R0 -
     9.0 * a * theta_beta * beta_sinw * mu_x * powi(R0, 2) * p_w -
     12.0 * a * k * powi(B, 2) * Omega * mu_x * lambda_i0 - 48.0 * a * lambda_i0 * Omega * beta_cosw * e * B -
     12.0 * a * theta_sinw * Omega * powi(R0, 2) * lambda_i0 - 24.0 * a * lambda_i0 * powi(R0, 2) * p_w +
     48.0 * a * mu_z * Omega * beta_cosw * e * R0 + 6.0 * a * theta_sinw * Omega * powi(B, 2) * mu_x * beta_cosw +
     12.0 * a * k * powi(R0, 2) * Omega * mu_x * mu_z - 3.0 * a * theta_beta * beta_cosw * mu_x * powi(R0, 2) * q_w -
     18.0 * a * theta_sinw * Omega * mu_x * beta_cosw * e * B + 8.0 * a * k * powi(B, 3) * Omega * beta_cosw * e -
     6.0 * a * powi(B, 2) * q_w * mu_x * beta_sinw - 12.0 * a * Omega * powi(beta_sinw, 2) * e * mu_x * B +
     6.0 * a * powi(R0, 2) * q_w * mu_x * beta_sinw - 3.0 * a * theta_cosw * mu_x * powi(R0, 2) * q_w -
     6.0 * a * powi(B, 2) * p_w * mu_x * beta_cosw - 12.0 * a * powi(mu_x, 2) * Omega * beta_0 * beta_sinw * R0 -
     24.0 * a * theta_0 * Omega * mu_x * mu_z * R0 - 9.0 * a * theta_sinw * mu_x * powi(R0, 2) * p_w -
     48.0 * a * mu_z * Omega * beta_cosw * e * B - 24.0 * a * mu_z * Omega * beta_cosw * powi(R0, 2) +
     24.0 * a * lambda_i0 * powi(B, 2) * p_w + 8.0 * cl0 * Omega * powi(B, 3) * beta_cosw +
     6.0 * a * theta_cosw * Omega * powi(R0, 2) * mu_x * beta_sinw + 6.0 * a * k * powi(R0, 4) * Omega * beta_cosw -
     8.0 * a * theta_beta * Omega * beta_0 * powi(R0, 3) * beta_cosw +
     12.0 * a * powi(mu_x, 2) * Omega * beta_0 * beta_sinw * B -
     6.0 * a * Omega * powi(beta_sinw, 2) * powi(R0, 2) * mu_x + 6.0 * a * k * powi(R0, 4) * p_w +
     12.0 * a * Omega * powi(beta_cosw, 2) * e * mu_x * B - 24.0 * cl0 * Omega * mu_x * mu_z * R0 -
     6.0 * a * k * powi(B, 4) * p_w - 6.0 * a * theta_cosw * Omega * powi(B, 2) * mu_x * beta_sinw -
     24.0 * a * mu_z * powi(R0, 2) * p_w + 24.0 * a * theta_beta * Omega * beta_0 * mu_x * lambda_i0 * B +
     6.0 * cl0 * Omega * powi(mu_x, 2) * beta_cosw * R0 - 8.0 * cl0 * Omega * powi(R0, 3) * beta_cosw +
     48.0 * a * lambda_i0 * Omega * beta_cosw * e * R0 +
     6.0 * a * lambda_i0 * Omega * E_x * powi(R0, 2) * mu_x * beta_sinw -
     8.0 * a * theta_beta * beta_0 * powi(R0, 3) * p_w + 8.0 * a * theta_beta * beta_0 * powi(B, 3) * p_w -
     8.0 * a * theta_0 * Omega * powi(R0, 3) * beta_cosw -
     12.0 * a * theta_beta * Omega * beta_sinw * powi(R0, 2) * lambda_i0 +
     12.0 * a * theta_beta * Omega * beta_cosw * powi(mu_x, 2) * beta_0 * R0 +
     8.0 * a * theta_0 * Omega * powi(B, 3) * beta_cosw +
     12.0 * a * theta_beta * Omega * beta_0 * powi(R0, 2) * beta_cosw * e +
     12.0 * a * theta_0 * Omega * powi(R0, 2) * beta_cosw * e +
     3.0 * a * theta_beta * Omega * beta_cosw * mu_x * lambda_i0 * E_x * powi(B, 2)) /
    Omega;
double CY =
    1 / 96.0 * sigma *
    (-48.0 * a * lambda_i0 * Omega * mu_x * beta_0 * B + 6.0 * a * theta_cosw * Omega * powi(R0, 2) * mu_x * beta_cosw +
     48.0 * a * mu_z * Omega * beta_sinw * e * B - 8.0 * cl0 * Omega * powi(B, 3) * beta_sinw +
     48.0 * a * lambda_i0 * Omega * beta_sinw * e * B + 48.0 * a * mu_z * Omega * mu_x * beta_0 * R0 -
     6.0 * a * theta_sinw * Omega * mu_x * beta_sinw * e * R0 + 24.0 * a * mu_z * powi(B, 2) * q_w +
     3.0 * a * theta_sinw * mu_x * powi(B, 2) * q_w + 6.0 * a * k * powi(R0, 4) * q_w -
     24.0 * a * mu_z * Omega * beta_sinw * powi(B, 2) -
     6.0 * a * theta_beta * Omega * powi(beta_sinw, 2) * mu_x * e * R0 -
     3.0 * a * theta_sinw * Omega * mu_x * lambda_i0 * E_x * powi(R0, 2) +
     6.0 * a * powi(R0, 2) * p_w * mu_x * beta_sinw - 12.0 * a * mu_x * Omega * beta_cosw * beta_sinw * powi(R0, 2) -
     12.0 * a * theta_beta * Omega * beta_sinw * powi(mu_x, 2) * beta_0 * B +
     6.0 * a * theta_cosw * Omega * mu_x * beta_cosw * e * R0 -
     3.0 * a * theta_beta * beta_cosw * mu_x * powi(R0, 2) * p_w -
     6.0 * a * theta_cosw * Omega * mu_x * beta_cosw * powi(B, 2) +
     24.0 * a * powi(lambda_i0, 2) * Omega * E_x * powi(B, 2) - 18.0 * a * powi(B, 2) * q_w * mu_x * beta_cosw +
     24.0 * a * mu_z * Omega * beta_sinw * powi(R0, 2) + 12.0 * a * theta_cosw * Omega * powi(B, 2) * lambda_i0 -
     18.0 * a * mu_x * Omega * beta_cosw * lambda_i0 * E_x * powi(B, 2) -
     12.0 * a * theta_0 * Omega * powi(B, 2) * mu_x * beta_0 +
     6.0 * a * theta_beta * Omega * powi(beta_cosw, 2) * mu_x * e * R0 -
     6.0 * a * theta_beta * Omega * powi(beta_sinw, 2) * powi(B, 2) * mu_x +
     6.0 * a * theta_beta * Omega * powi(beta_sinw, 2) * mu_x * e * B +
     12.0 * a * theta_beta * Omega * beta_sinw * powi(mu_x, 2) * beta_0 * R0 +
     24.0 * a * mu_z * Omega * lambda_i0 * E_x * powi(B, 2) +
     8.0 * a * theta_beta * Omega * beta_0 * powi(B, 3) * lambda_i0 * E_x -
     3.0 * a * k * powi(R0, 2) * Omega * powi(mu_x, 2) * beta_sinw + 12.0 * cl0 * Omega * powi(B, 2) * beta_sinw * e +
     12.0 * a * theta_beta * Omega * beta_cosw * powi(B, 2) * mu_z - 12.0 * cl0 * Omega * powi(R0, 2) * beta_sinw * e -
     8.0 * a * k * powi(B, 3) * Omega * beta_sinw * e + 8.0 * cl0 * Omega * powi(R0, 3) * beta_sinw +
     3.0 * a * theta_beta * Omega * beta_sinw * mu_x * lambda_i0 * E_x * powi(B, 2) -
     12.0 * a * theta_cosw * Omega * powi(R0, 2) * mu_z +
     6.0 * a * theta_beta * Omega * powi(beta_sinw, 2) * powi(R0, 2) * mu_x + 8.0 * cl0 * powi(B, 3) * q_w -
     6.0 * a * k * powi(B, 4) * q_w - 6.0 * a * k * powi(R0, 4) * Omega * beta_sinw -
     24.0 * a * Omega * beta_sinw * e * mu_x * beta_cosw * B - 3.0 * a * theta_sinw * mu_x * powi(R0, 2) * q_w -
     8.0 * a * theta_0 * powi(R0, 3) * q_w - 6.0 * a * powi(B, 2) * p_w * mu_x * beta_sinw -
     3.0 * a * theta_beta * beta_sinw * mu_x * powi(R0, 2) * q_w +
     24.0 * a * Omega * beta_cosw * e * mu_x * beta_sinw * R0 + 12.0 * a * theta_cosw * Omega * powi(B, 2) * mu_z +
     6.0 * a * k * powi(R0, 4) * Omega * lambda_i0 * E_x - 24.0 * a * lambda_i0 * Omega * beta_sinw * powi(B, 2) -
     6.0 * a * theta_0 * Omega * powi(mu_x, 2) * beta_sinw * B + 8.0 * a * theta_0 * powi(B, 3) * q_w -
     6.0 * a * theta_cosw * Omega * mu_x * beta_cosw * e * B - 6.0 * cl0 * Omega * powi(mu_x, 2) * beta_sinw * B -
     3.0 * a * theta_cosw * mu_x * powi(R0, 2) * p_w + 6.0 * cl0 * Omega * powi(mu_x, 2) * beta_sinw * R0 +
     6.0 * a * theta_sinw * Omega * mu_x * beta_sinw * e * B -
     36.0 * a * powi(mu_x, 2) * Omega * beta_cosw * beta_0 * R0 - 8.0 * a * theta_beta * beta_0 * powi(R0, 3) * q_w -
     6.0 * a * k * powi(B, 4) * Omega * lambda_i0 * E_x +
     12.0 * a * theta_beta * Omega * powi(beta_0, 2) * powi(R0, 2) * mu_x +
     12.0 * cl0 * Omega * powi(R0, 2) * mu_x * beta_0 + 8.0 * a * theta_beta * beta_0 * powi(B, 3) * q_w +
     12.0 * a * theta_0 * Omega * powi(R0, 2) * mu_x * beta_0 -
     12.0 * a * theta_cosw * Omega * powi(R0, 2) * lambda_i0 -
     6.0 * a * theta_beta * Omega * powi(beta_cosw, 2) * mu_x * e * B - 48.0 * a * mu_z * Omega * beta_sinw * e * R0 -
     12.0 * a * theta_beta * Omega * powi(beta_0, 2) * powi(B, 2) * mu_x -
     6.0 * a * theta_sinw * Omega * powi(B, 2) * mu_x * beta_sinw - 8.0 * cl0 * Omega * powi(R0, 3) * lambda_i0 * E_x -
     24.0 * a * mu_z * powi(R0, 2) * q_w - 6.0 * a * theta_beta * Omega * powi(beta_cosw, 2) * mu_x * powi(B, 2) +
     3.0 * a * theta_cosw * mu_x * powi(B, 2) * p_w - 8.0 * cl0 * powi(R0, 3) * q_w +
     12.0 * a * mu_x * Omega * beta_cosw * beta_sinw * powi(B, 2) + 8.0 * a * k * powi(R0, 3) * Omega * beta_sinw * e +
     18.0 * a * powi(R0, 2) * q_w * mu_x * beta_cosw + 3.0 * a * theta_beta * beta_sinw * mu_x * powi(B, 2) * q_w +
     6.0 * a * k * powi(B, 4) * Omega * beta_sinw - 12.0 * a * theta_beta * Omega * beta_cosw * powi(R0, 2) * mu_z +
     3.0 * a * k * powi(B, 2) * Omega * powi(mu_x, 2) * beta_sinw +
     6.0 * a * theta_beta * Omega * powi(beta_cosw, 2) * powi(R0, 2) * mu_x +
     3.0 * a * theta_beta * beta_cosw * mu_x * powi(B, 2) * p_w +
     6.0 * a * theta_sinw * Omega * powi(R0, 2) * mu_x * beta_sinw +
     12.0 * a * theta_beta * Omega * beta_0 * powi(B, 2) * beta_sinw * e -
     48.0 * a * lambda_i0 * Omega * beta_sinw * e * R0 + 36.0 * a * powi(mu_x, 2) * Omega * beta_cosw * beta_0 * B -
     24.0 * a * powi(lambda_i0, 2) * Omega * E_x * powi(R0, 2) -
     8.0 * a * theta_beta * Omega * beta_0 * powi(B, 3) * beta_sinw +
     8.0 * a * theta_beta * Omega * beta_0 * powi(R0, 3) * beta_sinw +
     6.0 * a * theta_0 * Omega * powi(mu_x, 2) * beta_sinw * R0 -
     8.0 * a * theta_beta * Omega * beta_0 * powi(R0, 3) * lambda_i0 * E_x +
     8.0 * a * theta_0 * Omega * powi(R0, 3) * beta_sinw - 8.0 * a * theta_0 * Omega * powi(B, 3) * beta_sinw +
     18.0 * a * mu_x * Omega * beta_cosw * lambda_i0 * E_x * powi(R0, 2) -
     12.0 * a * theta_0 * Omega * powi(R0, 2) * beta_sinw * e +
     8.0 * a * theta_0 * Omega * powi(B, 3) * lambda_i0 * E_x - 24.0 * a * lambda_i0 * powi(R0, 2) * q_w +
     3.0 * a * theta_sinw * Omega * mu_x * lambda_i0 * E_x * powi(B, 2) +
     12.0 * a * theta_0 * Omega * powi(B, 2) * beta_sinw * e -
     3.0 * a * theta_beta * Omega * beta_sinw * mu_x * lambda_i0 * E_x * powi(R0, 2) +
     24.0 * a * lambda_i0 * powi(B, 2) * q_w - 12.0 * a * theta_beta * Omega * beta_0 * powi(R0, 2) * beta_sinw * e -
     6.0 * a * theta_sinw * Omega * powi(mu_x, 2) * beta_0 * B -
     24.0 * a * mu_z * Omega * lambda_i0 * E_x * powi(R0, 2) +
     12.0 * a * theta_beta * Omega * beta_cosw * powi(B, 2) * lambda_i0 -
     8.0 * a * theta_0 * Omega * powi(R0, 3) * lambda_i0 * E_x +
     24.0 * a * lambda_i0 * Omega * beta_sinw * powi(R0, 2) - 12.0 * cl0 * Omega * powi(B, 2) * mu_x * beta_0 -
     12.0 * a * theta_beta * Omega * beta_cosw * powi(R0, 2) * lambda_i0 -
     8.0 * a * k * powi(R0, 3) * Omega * mu_x * beta_0 + 6.0 * a * theta_sinw * Omega * powi(mu_x, 2) * beta_0 * R0 +
     8.0 * a * k * powi(B, 3) * Omega * mu_x * beta_0 + 8.0 * cl0 * Omega * powi(B, 3) * lambda_i0 * E_x -
     48.0 * a * mu_z * Omega * mu_x * beta_0 * B + 48.0 * a * lambda_i0 * Omega * mu_x * beta_0 * R0) /
    Omega;
