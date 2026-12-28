// Phase 1527, finding 1527: follow-up to Phases 1470 and 1508 (CSP Level 3).
// Verifies SHA-256, SHA-384, and SHA-512 inline hash matching for
// script-src-elem and style-src-elem, including case-insensitive algorithm
// prefixes, base64url (- / _) normalization, ignoring 'unsafe-inline' when a
// hash is present, nonce-or-hash disjunction, report-only violation emission,
// multiple-policy intersection, and end-to-end HTML <script> and <style>
// enforcement (both cascade via getComputedStyle and CSSOM sheet.cssRules).
TEST(csp_inline_hash_verification) {
    using namespace litebird;

    constexpr const char* kScript256 = "window.h256 = true;";
    constexpr const char* kHash256 = "'sha256-Xyg78oXfiJnD19HQ4TDD9jN0IYDhhDbNNBLWUDOmQW4='";

    constexpr const char* kScript384 = "window.h384 = true;";
    constexpr const char* kHash384 = "'sha384-fY721zNTbzvFfZ5dgxDXLVeVyBcvMx0WyA89laxPqz9CiZNOnm+16/86vLSkzCuY'";

    constexpr const char* kScript512 = "window.h512 = true;";
    constexpr const char* kHash512 =
        "'sha512-8p7Cw+IZ8awQSG+C7S3GgHWzPTQVp0RNSvsdtGPbSD49yFY/nP62vvV0c0ONcL5KQpTC0VL4fuTTY9a0GGSAfA=='";

    constexpr const char* kBlockedScript = "window.blocked = true;";
    constexpr const char* kStyle256 = "#ok{color:rgb(1, 2, 3);}";
    constexpr const char* kStyleHash256 = "'sha256-zNVKoORo0YuoVuFWYMPNyWkQ6lmA4qsA6JIGoOzjYcQ='";
    constexpr const char* kStyleBlocked = "#bad{color:rgb(9, 9, 9);}";

    constexpr const char* kB64UrlScript = "window.url = 1; // test base64url";
    constexpr const char* kB64UrlHash256 = "'sha256-QstUtm8E05HFtXYq3wMNC3g-p_cTEeRrXyx8pkH8QwE='";
    constexpr const char* kB64UrlHash384 = "'sha384-p2f97PY4U4rbrwtRE_kaHlCSb-j8FGj2RYg53KkJJMH_8XUK0c38qwkiw9jcKDYb'";
    constexpr const char* kB64UrlHash512 =
        "'sha512-8pzBnQeduPEbEKpRKq7ziuQ3S6NscU5EjlLl9u0wyho9mY-rQMPs3-hkP9tWOvnCjfucrvSfrz-VZlX2S66Q3w=='";

    // 1. Unit checks: SHA-256, SHA-384, SHA-512 matching and mismatching.
    {
        ContentSecurityPolicy csp;
        csp.add_header(std::string("script-src 'unsafe-inline' ") + kHash256 + " " + kHash384 + " " + kHash512);

        assert(csp.allows_inline_content("script-src-elem", kScript256));
        assert(csp.allows_inline_content("script-src-elem", kScript384));
        assert(csp.allows_inline_content("script-src-elem", kScript512));

        // 'unsafe-inline' must be ignored because hash sources are present.
        std::vector<CspViolation> v;
        assert(!csp.allows_inline_content("script-src-elem", kBlockedScript, {}, &v));
        assert(v.size() == 1);
        assert(v[0].disposition == "enforce");
        assert(v[0].violated_directive == "script-src");
        assert(v[0].effective_directive == "script-src-elem");
        assert(v[0].blocked_uri == "inline");

        // Empty content with no matching nonce must fail when hashes are present.
        assert(!csp.allows_inline_content("script-src-elem", ""));
        assert(!csp.allows_inline("script-src-elem"));

        // Exact byte sensitivity: adding trailing whitespace invalidates the hash.
        assert(!csp.allows_inline_content("script-src-elem", std::string(kScript256) + " "));
    }

    // 2. Case-insensitive algorithm prefix, case-sensitive digest, and base64url (- / _).
    {
        ContentSecurityPolicy csp;
        csp.add_header("script-src 'SHA256-QstUtm8E05HFtXYq3wMNC3g-p_cTEeRrXyx8pkH8QwE=' "
                       "'ShA384-p2f97PY4U4rbrwtRE_kaHlCSb-j8FGj2RYg53KkJJMH_8XUK0c38qwkiw9jcKDYb' "
                       "'SHA512-8pzBnQeduPEbEKpRKq7ziuQ3S6NscU5EjlLl9u0wyho9mY-rQMPs3-hkP9tWOvnCjfucrvSfrz-VZlX2S66Q3w=='");
        assert(csp.allows_inline_content("script-src-elem", kB64UrlScript));

        // Wrong case inside base64 digest must be rejected.
        ContentSecurityPolicy bad_case;
        bad_case.add_header("script-src 'sha256-xyg78oXfiJnD19HQ4TDD9jN0IYDhhDbNNBLWUDOmQW4='");
        assert(!bad_case.allows_inline_content("script-src-elem", kScript256));

        // Verify base64url works independently per algorithm.
        for (const char* hash_expr : {kB64UrlHash256, kB64UrlHash384, kB64UrlHash512}) {
            ContentSecurityPolicy single;
            single.add_header(std::string("script-src ") + hash_expr);
            assert(single.allows_inline_content("script-src-elem", kB64UrlScript));
            assert(!single.allows_inline_content("script-src-elem", kBlockedScript));
        }
    }

    // 3. Nonce-or-hash disjunction, multiple-policy intersection, and report-only.
    {
        ContentSecurityPolicy csp;
        csp.add_header(std::string("script-src 'nonce-ok123' ") + kHash256);
        assert(csp.allows_inline_content("script-src-elem", kBlockedScript, "ok123"));
        assert(csp.allows_inline_content("script-src-elem", kScript256, "wrong"));
        assert(!csp.allows_inline_content("script-src-elem", kBlockedScript, "wrong"));

        // Intersection across multiple enforced policies: both must allow.
        ContentSecurityPolicy multi;
        multi.add_header(std::string("script-src ") + kHash256 + " " + kHash384);
        multi.add_header(std::string("script-src ") + kHash256);
        assert(multi.allows_inline_content("script-src-elem", kScript256));
        assert(!multi.allows_inline_content("script-src-elem", kScript384));

        // Report-only hash policy never blocks and emits disposition="report".
        ContentSecurityPolicy ro;
        ro.add_report_only_header(std::string("style-src ") + kStyleHash256);
        std::vector<CspViolation> rv;
        assert(ro.allows_inline_content("style-src-elem", kStyle256, {}, &rv));
        assert(rv.empty());
        assert(ro.allows_inline_content("style-src-elem", kStyleBlocked, {}, &rv));
        assert(rv.size() == 1);
        assert(rv[0].disposition == "report");
        assert(rv[0].violated_directive == "style-src");
        assert(rv[0].effective_directive == "style-src-elem");
    }

    // 4. End-to-end HTML page: <script> SHA-256/384/512 and <style> SHA-256
    //    (both computed style cascade and CSSOM sheet.cssRules).
    {
        const std::string html = std::string(R"HTML(<!doctype html>
<html><head>
<meta http-equiv="Content-Security-Policy" content="default-src 'none'; script-src 'unsafe-inline' )HTML") +
            kHash256 + " " + kHash384 + " " + kHash512 + " " + kB64UrlHash256 +
            R"HTML( 'nonce-reader'; style-src 'unsafe-inline' )HTML" + kStyleHash256 +
            R"HTML(">
<script>window.h256 = true;</script>
<script>window.h384 = true;</script>
<script>window.h512 = true;</script>
<script>window.url = 1; // test base64url</script>
<script>window.blocked = true;</script>
<style id="s_ok">#ok{color:rgb(1, 2, 3);}</style>
<style id="s_bad">#bad{color:rgb(9, 9, 9);}</style>
</head><body>
<div id="ok">ok</div>
<div id="bad">bad</div>
<script nonce="reader">
window.okColor = getComputedStyle(document.getElementById('ok')).color;
window.badColor = getComputedStyle(document.getElementById('bad')).color;
window.okRules = document.getElementById('s_ok').sheet.cssRules.length;
window.badRules = document.getElementById('s_bad').sheet.cssRules.length;
</script>
</body></html>)HTML";

        auto doc = std::make_shared<Document>();
        doc->set_url("https://app.example/hash-test.html");
        JsInterpreter js(doc);
        js.load_page(html);

        assert(js.eval("window.h256 === true").to_string() == "true");
        assert(js.eval("window.h384 === true").to_string() == "true");
        assert(js.eval("window.h512 === true").to_string() == "true");
        assert(js.eval("window.url === 1").to_string() == "true");
        assert(js.eval("window.blocked === undefined").to_string() == "true");

        assert(js.eval("window.okColor").to_string() == "rgb(1, 2, 3)");
        assert(js.eval("window.badColor").to_string() == "rgb(0, 0, 0)");
        assert(js.eval("window.okRules").to_number() == 1);
        assert(js.eval("window.badRules").to_number() == 0);
    }
}
