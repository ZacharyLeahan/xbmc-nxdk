// SPDX-License-Identifier: MIT
struct Cleanup {
    int &count;
    ~Cleanup() { ++count; }
};
void Raise(int value, int &count)
{
    Cleanup marker{count};
    throw value;
}
