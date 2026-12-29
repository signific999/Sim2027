// Adapted from HeliSharp (Apache-2.0), including local PCFS changes.
// Modified for native C++ fixed-size rotor calculations in Sim2027.
CT = -1.0 / 24.0 * sigma *
     (-6.0 * Omega * powi(B, 2) * a * lambda_i0 + 4.0 * Omega * powi(R0, 3) * a * theta_0 -
      3.0 * a * k * Omega * powi(R0, 4) + 3.0 * a * k * Omega * powi(B, 4) -
      6.0 * Omega * mu_x * R0 * a * beta_cosw * e - 6.0 * Omega * powi(B, 2) * a * theta_beta * beta_sinw * mu_x -
      3.0 * Omega * powi(R0, 2) * powi(mu_x, 2) * a * k - 6.0 * Omega * powi(B, 2) * a * theta_sinw * mu_x +
      6.0 * Omega * powi(mu_x, 2) * R0 * cl0 - 6.0 * Omega * powi(mu_x, 2) * B * cl0 - 4.0 * Omega * powi(B, 3) * cl0 +
      6.0 * Omega * powi(R0, 2) * a * theta_beta * beta_sinw * mu_x + 6.0 * Omega * powi(R0, 2) * a * mu_z +
      6.0 * Omega * mu_x * B * a * beta_cosw * e - 6.0 * Omega * powi(B, 2) * a * mu_z +
      4.0 * Omega * powi(R0, 3) * cl0 + 6.0 * Omega * powi(R0, 2) * a * lambda_i0 +
      6.0 * Omega * powi(mu_x, 2) * R0 * a * theta_beta * beta_0 + 6.0 * Omega * powi(mu_x, 2) * R0 * a * theta_0 -
      6.0 * Omega * powi(mu_x, 2) * B * a * theta_0 - 6.0 * Omega * powi(mu_x, 2) * B * a * theta_beta * beta_0 +
      6.0 * Omega * powi(R0, 2) * a * theta_sinw * mu_x + 3.0 * powi(R0, 2) * a * p_w * mu_x +
      3.0 * Omega * powi(B, 2) * powi(mu_x, 2) * a * k - 3.0 * powi(B, 2) * a * p_w * mu_x +
      4.0 * Omega * powi(R0, 3) * a * theta_beta * beta_0 - 4.0 * Omega * powi(B, 3) * a * theta_0 -
      4.0 * Omega * powi(B, 3) * a * theta_beta * beta_0) /
     Omega;
