// Bounded Newton iteration with partial pivoting and backtracking.
template<class Residual>
double solveBalance(std::vector<double> &x,const std::vector<double> &lo,
                    const std::vector<double> &hi,Residual residual)
{
    using namespace std;
    using Vec=vector<double>;
    const int n=int(x.size());
    auto norm = [](const Vec &f) { return sqrt(inner_product(f.begin(), f.end(), f.begin(), 0.)); };
    auto f = residual(x);
    for (int iter = 0; iter < 15 && norm(f) > 1e-6; iter++)
    {
        vector<Vec> matrix(n, Vec(n + 1));
        for (int col = 0; col < n; col++)
        {
            auto z = x;
            double h = z[col] + .0001 > hi[col] ? -.0001 : .0001;
            z[col] += h;
            auto other = residual(z);
            for (int i = 0; i < n; i++)
                matrix[i][col] = (other[i] - f[i]) / h;
            matrix[col][n] = -f[col];
        }
        bool singular = false;
        for (int k = 0; k < n; k++)
        {
            int pivot = k;
            for (int i = k + 1; i < n; i++)
                if (abs(matrix[i][k]) > abs(matrix[pivot][k]))
                    pivot = i;
            swap(matrix[k], matrix[pivot]);
            double d = matrix[k][k];
            if (abs(d) < 1e-10)
            {
                singular = true;
                break;
            }
            for (int j = k; j <= n; j++)
                matrix[k][j] /= d;
            for (int i = 0; i < n; i++)
                if (i != k)
                {
                    double m = matrix[i][k];
                    for (int j = k; j <= n; j++)
                        matrix[i][j] -= m * matrix[k][j];
                }
        }
        if (singular)
            break;
        bool better = false;
        for (double stepSize = 1; stepSize > .01; stepSize *= .5)
        {
            auto z = x;
            for (int i = 0; i < n; i++)
                z[i] = clamp(x[i] + stepSize * matrix[i][n], lo[i], hi[i]);
            auto g = residual(z);
            if (norm(g) < norm(f))
            {
                x = z;
                f = g;
                better = true;
                break;
            }
        }
        if (!better)
            break;
    }
    return norm(residual(x));
}
