#pragma once
#include <bits/stdc++.h>

class BigInt {
public:
    static constexpr int BASE = 1000000000; // 1e9
    static constexpr int BASE_DIGS = 9;
    bool neg;
    std::vector<int> d; // little-endian

    BigInt(): neg(false) {}
    BigInt(long long v){ *this = v; }
    BigInt(const std::string &s){ fromString(s); }

    BigInt& operator=(long long v){
        neg = v < 0; if (neg) v = -v;
        d.clear();
        while (v){ d.push_back(int(v % BASE)); v /= BASE; }
        trim();
        return *this;
    }

    void trim(){
        while (!d.empty() && d.back()==0) d.pop_back();
        if (d.empty()) neg = false;
    }

    static int cmpAbs(const BigInt &a, const BigInt &b){
        if (a.d.size()!=b.d.size()) return a.d.size()<b.d.size()? -1:1;
        for (int i=(int)a.d.size()-1;i>=0;--i){ if (a.d[i]!=b.d[i]) return a.d[i]<b.d[i]? -1:1; }
        return 0;
    }

    static BigInt addAbs(const BigInt &a, const BigInt &b){
        BigInt r; r.d.resize(std::max(a.d.size(), b.d.size())+1, 0);
        long long carry = 0;
        for (size_t i=0;i<r.d.size();++i){
            long long cur = carry;
            if (i<a.d.size()) cur += a.d[i];
            if (i<b.d.size()) cur += b.d[i];
            r.d[i] = int(cur % BASE);
            carry = cur / BASE;
        }
        r.trim();
        return r;
    }

    static BigInt subAbs(const BigInt &a, const BigInt &b){ // |a|>=|b|
        BigInt r; r.d.resize(a.d.size(), 0);
        long long carry = 0;
        for (size_t i=0;i<a.d.size();++i){
            long long cur = (long long)a.d[i] - (i<b.d.size()?b.d[i]:0) - carry;
            if (cur<0){ cur += BASE; carry = 1; } else carry = 0;
            r.d[i] = int(cur);
        }
        r.trim();
        return r;
    }

    static void mulInt(const BigInt &a, int m, BigInt &r){
        r.neg = a.neg; r.d.assign(a.d.size()+1, 0);
        long long carry = 0;
        for (size_t i=0;i<a.d.size();++i){
            long long cur = carry + 1LL*a.d[i]*m;
            r.d[i] = int(cur % BASE);
            carry = cur / BASE;
        }
        if (carry) r.d[a.d.size()] = (int)carry; else r.d.pop_back();
        r.trim();
    }

    static BigInt mulAbs(const BigInt &a, const BigInt &b){
        BigInt r; r.neg = false; r.d.assign(a.d.size()+b.d.size(), 0);
        for (size_t i=0;i<a.d.size();++i){
            unsigned long long carry = 0ULL;
            for (size_t j=0;j<b.d.size() || carry; ++j){
                unsigned __int128 cur = (unsigned __int128)r.d[i+j] + (unsigned __int128)(carry);
                if (j<b.d.size()) cur += (unsigned __int128)a.d[i] * (unsigned __int128)b.d[j];
                r.d[i+j] = (int)(cur % BASE);
                carry = (unsigned long long)(cur / BASE);
            }
        }
        r.trim();
        return r;
    }

    static void shl(BigInt &a, int k){ if (a.d.empty()) return; a.d.insert(a.d.begin(), k, 0); }

    static std::pair<BigInt, BigInt> divmodAbs(const BigInt &a, const BigInt &b){
        // assumes |b|>0
        if (cmpAbs(a,b) < 0) return {BigInt(0), a};
        BigInt normA=a, normB=b; normA.neg=normB.neg=false;
        int n = (int)normA.d.size(), m=(int)normB.d.size();
        int f = BASE / (normB.d.back()+1);
        if (f>1){
            BigInt tmp; mulInt(normA, f, normA); mulInt(normB, f, normB);
        }
        BigInt q; q.d.assign(n-m+1, 0);
        BigInt r = normA; r.d.push_back(0); // guard digit
        BigInt bshift;
        for (int k=n-m; k>=0; --k){
            long long r_hi2 = (long long)r.d[k+m] * BASE + r.d[k+m-1];
            long long dguess = r_hi2 / normB.d[m-1];
            if (dguess>=BASE) dguess = BASE-1;
            // build bshift = normB * dguess << k
            auto build_bshift = [&](long long dd){
                bshift = BigInt(); bshift.d.assign(k,0);
                unsigned long long carry=0ULL;
                for (size_t i=0;i<normB.d.size();++i){
                    unsigned __int128 cur = (unsigned __int128)normB.d[i]* (unsigned long long)dd + carry;
                    bshift.d.push_back((int)(cur % BASE));
                    carry = (unsigned long long)(cur / BASE);
                }
                if (carry) bshift.d.push_back((int)carry);
            };
            build_bshift(dguess);
            while (cmpAbs(r, bshift) < 0){
                dguess--;
                build_bshift(dguess);
            }
            // r -= bshift
            long long c=0;
            for (size_t i=0;i<r.d.size();++i){
                long long cur = (long long)r.d[i] - (i<bshift.d.size()?bshift.d[i]:0) - c;
                if (cur<0){ cur += BASE; c=1; } else c=0;
                r.d[i]=(int)cur;
            }
            r.trim(); r.d.push_back(0); // keep guard length
            q.d[k]=(int)dguess;
        }
        // undo normalization on remainder
        if (f>1){
            long long carry=0;
            for (int i=(int)r.d.size()-1;i>=0;--i){
                long long cur = r.d[i] + carry*BASE;
                r.d[i] = (int)(cur / f);
                carry = cur % f;
            }
            r.trim();
        }
        q.trim();
        return {q, r};
    }

    // comparisons
    friend bool operator<(const BigInt &a, const BigInt &b){
        if (a.neg != b.neg) return a.neg && !a.isZero();
        int cmp = cmpAbs(a,b);
        return a.neg ? (cmp>0) : (cmp<0);
    }
    friend bool operator==(const BigInt &a, const BigInt &b){ return a.neg==b.neg && a.d==b.d; }
    friend bool operator!=(const BigInt &a, const BigInt &b){ return !(a==b); }
    friend bool operator>(const BigInt &a, const BigInt &b){ return b<a; }
    friend bool operator<=(const BigInt &a, const BigInt &b){ return !(b<a); }
    friend bool operator>=(const BigInt &a, const BigInt &b){ return !(a<b); }

    bool isZero() const { return d.empty(); }

    // arithmetic
    friend BigInt operator-(BigInt a){ if (!a.isZero()) a.neg = !a.neg; return a; }

    friend BigInt operator+(const BigInt &a, const BigInt &b){
        if (a.neg==b.neg){ BigInt r = addAbs(a,b); r.neg = a.neg; return r; }
        int cmp = cmpAbs(a,b);
        if (cmp==0) return BigInt(0);
        if (cmp>0){ BigInt r = subAbs(a,b); r.neg = a.neg; return r; }
        BigInt r = subAbs(b,a); r.neg = b.neg; return r;
    }

    friend BigInt operator-(const BigInt &a, const BigInt &b){ return a + (-b); }

    friend BigInt operator*(const BigInt &a, const BigInt &b){
        BigInt r = mulAbs(a,b); r.neg = a.neg ^ b.neg; r.trim(); return r;
    }

    friend BigInt operator/(const BigInt &a, const BigInt &b){
        auto [q,r] = divmod(a,b); return q;
    }
    friend BigInt operator%(const BigInt &a, const BigInt &b){ auto [q,r]=divmod(a,b); (void)q; return r; }

    static std::pair<BigInt, BigInt> divmod(const BigInt &a, const BigInt &b){
        BigInt aa=a, bb=b;
        if (bb.isZero()) return {BigInt(0), BigInt(0)}; // undefined; avoid crash
        bool sgn = aa.neg ^ bb.neg;
        aa.neg=bb.neg=false;
        auto pr = divmodAbs(aa, bb);
        BigInt q = pr.first, r = pr.second;
        q.neg = sgn; q.trim();
        r.neg = a.neg; r.trim();
        return {q, r};
    }

    std::string toString() const{
        if (isZero()) return "0";
        std::string s = neg? "-" : "";
        int n = (int)d.size();
        s += std::to_string(d.back());
        char buf[16];
        for (int i=n-2;i>=0;--i){
            std::snprintf(buf, sizeof(buf), "%09d", d[i]);
            s += buf;
        }
        return s;
    }

    void fromString(std::string s){
        neg = false; d.clear();
        if (!s.empty() && (s[0]=='+' || s[0]=='-')){ neg = (s[0]=='-'); s = s.substr(1); }
        for (int i=(int)s.size(); i>0; i-=BASE_DIGS){
            int l = std::max(0, i-BASE_DIGS);
            int x = std::stoi(s.substr(l, i-l));
            d.push_back(x);
        }
        trim();
    }
};
