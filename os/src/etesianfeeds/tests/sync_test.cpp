// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// sync_test.cpp -- host test of etsync.h: c++ -std=c++17 -I.. sync_test.cpp
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include "etsync.h"

using namespace EtFeed;

static int bad = 0, checks = 0;
static void Is(const char* aWhat, const std::string& aGot, const std::string& aWant)
	{
	checks++;
	if (aGot != aWant)
		{
		bad++;
		printf("WRONG %s\n   got  \"%s\"\n   want \"%s\"\n", aWhat, aGot.c_str(), aWant.c_str());
		}
	}
static void Is(const char* aWhat, long long aGot, long long aWant)
	{
	checks++;
	if (aGot != aWant)
		{
		bad++;
		printf("WRONG %s: got %lld, want %lld\n", aWhat, aGot, aWant);
		}
	}

class CHost : public MSync
	{
public:
	int Marks(TMark aMark, TText<100>* aIds, int aMost)
		{
		int n = 0;
		for (; n < (int)left[aMark].size() && n < aMost; n++)
			{
			aIds[n].Clear();
			TSync::Put(aIds[n], left[aMark][n].c_str());
			}
		return n;
		}
	void Marked(TMark aMark, const TText<100>* aIds, int aCount)
		{
		for (int i = 0; i < aCount; i++)
			told += std::string(1, "ruSU"[aMark]) + aIds[i].s + " ";
		left[aMark].erase(left[aMark].begin(), left[aMark].begin() + aCount);
		}
	void Feed(const TText<100>& aId, const TText<500>& aUrl, const TText<200>& aTitle) { feeds += std::string(aId.s) + "|" + aUrl.s + "|" + aTitle.s + "\n"; }
	void FeedsEnd() { feeds += "end\n"; }
	void Story(const TText<100>& aFeed, const TItem& i, int aRead, int aStar)
		{
		char t[64];
		snprintf(t, sizeof t, "|%lld|%d|%d\n", i.time, aRead, aStar);
		stories += std::string(aFeed.s) + "|" + i.id.s + "|" + i.title.s + "|" + i.summary.s + "|" + i.link.s + t;
		text = i.text.s;
		count++;
		}
	std::vector<std::string> left[EMarks];
	std::string told, feeds, stories, text;
	int count = 0;
	};

static TSync sync;
static TAsk ask;

static void Begin(int aService, const char* aServer, TSync::TJob aJob, const char* aWhat = "")
	{
	TAccount a;
	a.service = aService;
	TSync::Put(a.server, aServer);
	TSync::Put(a.user, "me");
	TSync::Put(a.password, "a b&\"c");
	sync.Begin(a, aJob, aWhat);
	}
static std::string Next(CHost& h)
	{
	if (!sync.Next(ask, h))
		return "done";
	static const char* const m[] = { "GET ", "POST ", "DELETE " };
	return std::string(m[ask.method]) + ask.url.s + (ask.body.n ? (ask.json ? " J " : " F ") : "") + ask.body.s;
	}
// every answer is given in a block of its exact size, so that a read past the end is found by a checking build
static int Say(CHost& h, const std::string& s, int aStatus = 200)
	{
	std::vector<char> b(s.begin(), s.end());
	return sync.Answer(aStatus, b.empty() ? "" : &b[0], (int)b.size(), h);
	}

static std::string Raw(const std::string& aJson)
	{
	std::vector<char> b(aJson.begin(), aJson.end());
	TText<100> t;
	TJson(b.empty() ? "" : &b[0], (int)b.size()).Raw(t);
	return t.s;
	}
static std::string Plain(const std::string& aJson)
	{
	std::vector<char> b(aJson.begin(), aJson.end());
	TText<100> t;
	TJson(b.empty() ? "" : &b[0], (int)b.size()).Plain(t);
	return t.s;
	}

static const char KGoogleItems[] = "{\"id\":\"user/-/state/com.google/reading-list\",\"updated\":1767200000,\"items\":["
	"{\"frss:id\":\"1\",\"id\":\"tag:google.com,2005:reader/item/00064c3a1b\",\"published\":1767100000,\"title\":\"Caf\\u00e9 \\ud83d\\ude00 &amp; more\","
	"\"canonical\":[{\"href\":\"https://a.example/1?x=1&y=2\"}],\"alternate\":[{\"href\":\"https://wrong.example/\"}],"
	"\"categories\":[\"user/-/state/com.google/reading-list\",\"user/-/label/A \\\"b\\\"\",\"user/-/state/com.google/read\"],"
	"\"origin\":{\"streamId\":\"feed/3\",\"htmlUrl\":\"https://a.example/\",\"title\":\"A\"},\"summary\":{\"content\":\"<p>One</p><p>Two &lt;3<script>x</script></p>\"}},"
	"{\"id\":\"tag:google.com,2005:reader/item/2\",\"published\":\"1767100001\",\"title\":\"T\",\"alternate\":[{\"href\":\"https://a.example/2\"}],"
	"\"categories\":[\"user/-/state/com.google/starred\"],\"origin\":{\"streamId\":\"feed/4\"},\"content\":{\"content\":\"C\"},\"summary\":{\"content\":\"S\"}}],\"continuation\":\"5\"}";

int main()
	{
	Is("raw", Raw("\"a\\/b\\u0041\""), "a/bA");
	Is("raw of a number", Raw("4711"), "4711");
	Is("raw of null", Raw("null"), "");
	Is("raw of an object", Raw("{\"a\":1}"), "");
	Is("raw, too long", Raw("\"" + std::string(200, 'x') + "\""), "");
	Is("raw, no end", Raw("\"abc\\"), "abc");
	Is("plain", Plain("\"<b>a<\\/b>&nbsp;\\n b &amp; \\\"c\\\"\""), "a b & \"c\"");
	Is("half a pair", Plain("\"x\\ud83dy\""), "x\xEF\xBF\xBDy");
	Is("a zero", Plain("\"x\\u0000y\""), "x\xEF\xBF\xBDy");
	Is("cut in an escape", Plain("\"x\\u00"), "x\xEF\xBF\xBD");

	{
	CHost h;
	h.left[ERead] = { "tag:google.com,2005:reader/item/7" };
	h.left[EUnstar] = { "8", "9" };
	Begin(EFreshRss, "https://rss.example/", TSync::EPull);
	Is("login", Next(h), "POST https://rss.example/api/greader.php/accounts/ClientLogin F Email=me&Passwd=a%20b%26%22c");
	Is("login has no name yet", ask.auth.s, "");
	Is("login ok", Say(h, "SID=me/abc\nLSID=null\nAuth=me/abc\n"), ESyncOk);
	Is("token", Next(h), "GET https://rss.example/api/greader.php/reader/api/0/token");
	Is("auth", ask.auth.s, "GoogleLogin auth=me/abc");
	Is("token ok", Say(h, "tokZZZ\n"), ESyncOk);
	Is("read", Next(h), "POST https://rss.example/api/greader.php/reader/api/0/edit-tag F i=tag%3Agoogle.com%2C2005%3Areader%2Fitem%2F7&a=user%2F-%2Fstate%2Fcom.google%2Fread&T=tokZZZ");
	Is("read ok", Say(h, "OK"), ESyncOk);
	Is("unstar", Next(h), "POST https://rss.example/api/greader.php/reader/api/0/edit-tag F i=8&i=9&r=user%2F-%2Fstate%2Fcom.google%2Fstarred&T=tokZZZ");
	Is("unstar ok", Say(h, "OK"), ESyncOk);
	Is("told", h.told, "rtag:google.com,2005:reader/item/7 U8 U9 ");
	Is("feeds", Next(h), "GET https://rss.example/api/greader.php/reader/api/0/subscription/list?output=json");
	Is("feeds ok", Say(h, "{\"subscriptions\":[{\"id\":\"feed/3\",\"title\":\"A &amp; B\",\"categories\":[{\"id\":\"user/-/label/X\",\"label\":\"X\"}],\"url\":\"https:\\/\\/a.example\\/rss\",\"htmlUrl\":\"\"},"
		"{\"id\":\"feed/9\",\"title\":\"no address\",\"url\":\"javascript:1\"}, {\"id\":\"feed/4\",\"title\":\"\",\"url\":\"http://b.example/\"}]}"), ESyncOk);
	Is("the feeds", h.feeds, "feed/3|https://a.example/rss|A & B\nfeed/4|http://b.example/|\nend\n");
	Is("stories", Next(h), "GET https://rss.example/api/greader.php/reader/api/0/stream/contents/user/-/state/com.google/reading-list?output=json&n=200");
	Is("shorter", sync.Shorter(), 1);
	Is("stories again", Next(h), "GET https://rss.example/api/greader.php/reader/api/0/stream/contents/user/-/state/com.google/reading-list?output=json&n=100");
	Is("stories ok", Say(h, KGoogleItems), ESyncOk);
	Is("the stories", h.stories, "feed/3|tag:google.com,2005:reader/item/00064c3a1b|Caf\xC3\xA9 \xF0\x9F\x98\x80 & more|One Two <3|https://a.example/1?x=1&y=2|1767100000|1|0\n"
		"feed/4|tag:google.com,2005:reader/item/2|T|C|https://a.example/2|1767100001|0|1\n");
	Is("all", Next(h), "done");
	}
	{
	CHost h;
	Begin(EFreshRss, "rss.example/api/greader.php", TSync::EAdd, "https://n.example/?a=1&b=2");
	Is("address without https", Next(h), "POST https://rss.example/api/greader.php/accounts/ClientLogin F Email=me&Passwd=a%20b%26%22c");
	Say(h, "Auth=k");
	Next(h);
	Say(h, "t");
	Is("add", Next(h), "POST https://rss.example/api/greader.php/reader/api/0/subscription/quickadd F quickadd=https%3A%2F%2Fn.example%2F%3Fa%3D1%26b%3D2&T=t");
	Is("add refused", Say(h, "{\"numResults\":0,\"error\":\"x\"}"), ERefused);
	Begin(EFreshRss, "https://rss.example", TSync::ERemove, "feed/3");
	Next(h);
	Is("wrong password", Say(h, "Unauthorized!", 401), EWrongPassword);
	Is("interface off", Say(h, "Service Unavailable!", 503), EInterfaceOff);
	Is("no such server", Say(h, "<html>", 404), ENotSuchServer);
	Is("a web page", Say(h, "<html>\n<body>"), ENotSuchServer);
	Begin(EFreshRss, "https://rss.example", TSync::ERemove, "feed/3");
	Next(h);
	Say(h, "Auth=k");
	Next(h);
	Say(h, "t");
	Is("remove", Next(h), "POST https://rss.example/api/greader.php/reader/api/0/subscription/edit F ac=unsubscribe&s=feed%2F3&T=t");
	Is("removed", Say(h, "OK"), ESyncOk);
	Is("remove done", Next(h), "done");
	}
	{
	CHost h;
	for (int i = 0; i < 60; i++)
		h.left[ERead].push_back(std::to_string(100 + i));
	h.left[EStar] = { "5" };
	{
	CHost t;
	t.left[ERead] = { "31" };
	Begin(ENextcloud, "https://cloud.example/nc", TSync::ETell);
	Is("only told", Next(t), "POST https://cloud.example/nc/index.php/apps/news/api/v1-3/items/read/multiple J {\"itemIds\":[31]}");
	Say(t, "");
	Is("and nothing else", Next(t), "done");
	}
	Begin(ENextcloud, "https://cloud.example/nc", TSync::EPull);
	Next(h);
	Is("fifty at once", h.told + std::to_string(std::string(ask.body.s).size()), std::to_string(strlen("{\"itemIds\":[]}") + 50 * 4 - 1));
	Is("their address", ask.url.s, "https://cloud.example/nc/index.php/apps/news/api/v1-3/items/read/multiple");
	Is("basic", ask.auth.s, "Basic bWU6YSBiJiJj");
	Is("an empty answer", Say(h, ""), ESyncOk + 0);
	Is("the other ten", (long long)Next(h).size(), (long long)std::string("POST https://cloud.example/nc/index.php/apps/news/api/v1-3/items/read/multiple J {\"itemIds\":[]}").size() + 39);
	Say(h, "");
	Is("star", Next(h), "POST https://cloud.example/nc/index.php/apps/news/api/v1-3/items/star/multiple J {\"itemIds\":[5]}");
	Say(h, "[]");
	Is("nc feeds", Next(h), "GET https://cloud.example/nc/index.php/apps/news/api/v1-3/feeds");
	Is("nc feeds ok", Say(h, "{ \"feeds\" : [ {\"id\": 39, \"url\": \"http://feeds.example/x\", \"title\": \"The; X\", \"unreadCount\": 9, \"pinned\": true } ] , \"starredCount\": 2 }"), ESyncOk);
	Is("nc the feeds", h.feeds, "39|http://feeds.example/x|The; X\nend\n");
	Is("nc stories", Next(h), "GET https://cloud.example/nc/index.php/apps/news/api/v1-3/items?type=3&id=0&getRead=true&batchSize=200");
	Is("nc stories ok", Say(h, "{\"items\":[{\"id\":3443,\"guid\":\"http://g\",\"guidHash\":\"30\",\"url\":\"http://a.example/1\",\"title\":\"N\",\"author\":\"J\",\"pubDate\":1367270544,\"body\":\"<p>web<br>x</p>\","
		"\"enclosureMime\":null,\"feedId\":39,\"unread\":true,\"starred\":false,\"lastModified\":1367273003},{\"id\":3444,\"url\":null,\"title\":null,\"pubDate\":null,\"body\":null,\"feedId\":39,\"unread\":false,\"starred\":true}]}"), ESyncOk);
	Is("nc the stories", h.stories, "39|3443|N|web x|http://a.example/1|1367270544|0|0\n39|3444||||0|1|1\n");
	Is("nc starred", Next(h), "GET https://cloud.example/nc/index.php/apps/news/api/v1-3/items?type=2&id=0&getRead=true&batchSize=200");
	Is("nc starred may fail", sync.Optional(), 1);
	Is("nc starred ok", Say(h, "{\"items\":[]}"), ESyncOk);
	Is("nc done", Next(h), "done");
	Begin(ENextcloud, "https://cloud.example", TSync::EAdd, "https://n.example/\"x\\");
	Is("nc add", Next(h), "POST https://cloud.example/index.php/apps/news/api/v1-3/feeds J {\"url\":\"https://n.example/\\\"x\\\\\",\"folderId\":null}");
	Is("nc there already", Say(h, "{\"message\":\"x\"}", 409), ESyncOk);
	Begin(ENextcloud, "https://cloud.example", TSync::ERemove, "39");
	Is("nc remove", Next(h), "DELETE https://cloud.example/index.php/apps/news/api/v1-3/feeds/39");
	Is("nc not there", Say(h, "{}", 404), ERefused);
	Begin(ENextcloud, "https://cloud.example", TSync::ECheck);
	Is("nc check", Next(h), "GET https://cloud.example/index.php/apps/news/api/v1-3/feeds");
	Is("nc no such answer", Say(h, "{\"other\":[]}"), ENotSuchServer);
	Is("nc checked", Say(h, "{\"feeds\":[]}"), ESyncOk);
	Is("nc check done", Next(h), "done");
	}
	{
	CHost h;
	h.left[EUnread] = { "11", "12" };
	h.left[EStar] = { "13" };
	Begin(ETinyTiny, "https://tt.example/tt-rss/", TSync::EPull);
	Is("tt login", Next(h), "POST https://tt.example/tt-rss/api/ J {\"op\":\"login\",\"user\":\"me\",\"password\":\"a b&\\\"c\"}");
	Is("tt wrong", Say(h, "{\"seq\":0,\"status\":1,\"content\":{\"error\":\"LOGIN_ERROR\"}}"), EWrongPassword);
	Is("tt off", Say(h, "{\"seq\":0,\"status\":1,\"content\":{\"error\":\"API_DISABLED\"}}"), EInterfaceOff);
	Is("tt ok", Say(h, "{\"seq\":0,\"status\":0,\"content\":{\"session_id\":\"s1\",\"config\":{},\"api_level\":21}}"), ESyncOk);
	Is("tt unread", Next(h), "POST https://tt.example/tt-rss/api/ J {\"op\":\"updateArticle\",\"sid\":\"s1\",\"article_ids\":\"11,12\",\"mode\":1,\"field\":2}");
	Say(h, "{\"seq\":0,\"status\":0,\"content\":{\"status\":\"OK\",\"updated\":2}}");
	Is("tt star", Next(h), "POST https://tt.example/tt-rss/api/ J {\"op\":\"updateArticle\",\"sid\":\"s1\",\"article_ids\":\"13\",\"mode\":1,\"field\":0}");
	Say(h, "{\"seq\":0,\"status\":0,\"content\":{\"status\":\"OK\",\"updated\":1}}");
	Is("tt told", h.told, "u11 u12 S13 ");
	Is("tt feeds", Next(h), "POST https://tt.example/tt-rss/api/ J {\"op\":\"getFeeds\",\"sid\":\"s1\",\"cat_id\":-3}");
	Is("tt feeds ok", Say(h, "{\"seq\":0,\"status\":0,\"content\":[{\"feed_url\":\"https://a.example/f\",\"title\":\"F\",\"id\":2,\"unread\":5,\"has_icon\":false,\"cat_id\":0}]}"), ESyncOk);
	Is("tt the feeds", h.feeds, "2|https://a.example/f|F\nend\n");
	Is("tt stories", Next(h), "POST https://tt.example/tt-rss/api/ J {\"op\":\"getHeadlines\",\"sid\":\"s1\",\"feed_id\":-4,\"limit\":200,\"show_content\":true,\"view_mode\":\"all_articles\",\"order_by\":\"feed_dates\"}");
	Is("tt stories ok", Say(h, "{\"seq\":0,\"status\":0,\"content\":[{\"id\":71,\"guid\":\"SHA1:x\",\"unread\":false,\"marked\":true,\"published\":false,\"updated\":1700000000,\"is_updated\":false,\"title\":\"H\",\"link\":\"https://a.example/h\","
		"\"feed_id\":\"2\",\"tags\":[\"\"],\"labels\":[[-1025,\"l\",\"\",\"\"]],\"feed_title\":\"F\",\"content\":\"<div>body<\\/div>\",\"author\":\"\"}]}"), ESyncOk);
	Is("tt the stories", h.stories, "2|71|H|body|https://a.example/h|1700000000|1|1\n");
	Is("tt starred", Next(h), "POST https://tt.example/tt-rss/api/ J {\"op\":\"getHeadlines\",\"sid\":\"s1\",\"feed_id\":-1,\"limit\":200,\"show_content\":true,\"view_mode\":\"all_articles\",\"order_by\":\"feed_dates\"}");
	Is("tt starred ok", Say(h, "{\"seq\":0,\"status\":0,\"content\":[]}"), ESyncOk);
	Is("tt done", Next(h), "done");
	Begin(ETinyTiny, "https://tt.example/api", TSync::EAdd, "https://n.example/");
	Next(h);
	Say(h, "{\"seq\":0,\"status\":0,\"content\":{\"session_id\":\"s\"}}");
	Is("tt add", Next(h), "POST https://tt.example/api/ J {\"op\":\"subscribeToFeed\",\"sid\":\"s\",\"feed_url\":\"https://n.example/\"}");
	Is("tt add refused", Say(h, "{\"seq\":0,\"status\":0,\"content\":{\"status\":{\"code\":5,\"message\":\"no\"}}}"), ERefused);
	}
	{
	CHost h;
	Begin(ECloud, "https://cc.example/feeds/tok/", TSync::EPull);
	Is("cc", Next(h), "GET https://cc.example/feeds/tok/index.json");
	Is("cc ok", Say(h, "{\"feeds\":[{\"url\":\"https://a.example/f\",\"title\":\"F\"}],\"posts\":[{\"id\":\"p1\",\"feedURL\":\"https://a.example/f\",\"feed\":\"F\",\"title\":\"P\",\"summary\":\"short\",\"html\":\"<p>long</p>\","
		"\"link\":\"https://a.example/p\",\"published\":\"2026-12-31T10:00:00Z\"}]}"), ESyncOk);
	const std::string id = h.feeds.substr(0, 16);
	Is("cc the feeds", h.feeds, id + "|https://a.example/f|F\nend\n");
	Is("cc the stories", h.stories, id + "|p1|P|short|https://a.example/p|1798711200|-1|-1\n");
	Is("cc text", h.text, "long");
	Is("cc done", Next(h), "done");
	}
	// every beginning of an answer, and answers with a wrong character in them: nothing may be read past the end
	const std::string whole = KGoogleItems;
	int stories = 0;
	for (int round = 0; round < 3; round++)
		for (size_t n = 0; n <= whole.size(); n++)
			{
			CHost h;
			Begin(EFreshRss, "https://rss.example", TSync::EPull);
			Next(h);
			Say(h, "Auth=k");
			Next(h);
			Say(h, "t");
			Next(h);
			Say(h, "{\"subscriptions\":[]}");
			Next(h);
			std::string s = round ? whole : whole.substr(0, n);
			if (round && n < whole.size())
				s[n] = "\0\"\\}"[round];
			Say(h, s);
			stories += h.count;
			}
	Is("stories in broken answers", stories > 1000, 1);
	const std::string deep(100000, '[');
	CHost h;
	Is("very deep", Say(h, deep) != ESyncOk, 1);
	printf("etsync: %d checks, %d wrong\n", checks, bad);
	return bad ? 1 : 0;
	}
