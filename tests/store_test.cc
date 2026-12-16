#include <cassert>
#include <iostream>
#include "../src/UrlStore.h"
int main(){
 UrlStore s;
 auto a=s.create("https://example.com/page");
 assert(a && !a->code.empty());
 assert(!s.create("ftp://bad.example.com"));
 auto b=s.create("https://example.org","my-link");
 assert(b && b->code=="my-link");
 assert(!s.create("https://example.net","my-link")); // duplicate alias
 auto r=s.resolve("my-link"); assert(r && r->url=="https://example.org" && r->clicks==1);
 assert(s.stats("my-link")->clicks==1);
 assert(!s.resolve("nope"));
 assert(s.erase("my-link") && !s.stats("my-link"));
 std::cout<<"store_test passed\n"; return 0;
}
