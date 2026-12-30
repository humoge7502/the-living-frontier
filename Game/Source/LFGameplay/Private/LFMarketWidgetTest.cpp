#include "LFMarketWidget.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Unit test for the pure helpers of the Frontier Exchange panel (no widget, no RPC). The reply
 * shapes mirror Backend/nakama/index.js lf_market_* and Tests/Integration/nakama_market_smoke.mjs.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FLFMarketWidgetHelpersTest,
	"LivingFrontier.Social.MarketWidgetHelpers",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FLFMarketWidgetHelpersTest::RunTest(const FString& Parameters)
{
	// Listing id shape (client-generated idempotency key for lf_market_list).
	TestEqual(TEXT("listing id shape"), ULFMarketWidget::MakeListingId(TEXT("0123456789ABCDEF0123")), FString(TEXT("lst_0123456789ab")));
	TestTrue(TEXT("listing id within the 40-char backend rule"), ULFMarketWidget::MakeListingId(TEXT("abcd")).Len() <= 40);

	// Integer field parsing: digits only, bounded, overflow-safe.
	TestEqual(TEXT("plain integer"), ULFMarketWidget::ParseIntInRange(TEXT("5"), 1, 10), 5);
	TestEqual(TEXT("padded integer"), ULFMarketWidget::ParseIntInRange(TEXT("  7  "), 1, 10), 7);
	TestEqual(TEXT("leading zero"), ULFMarketWidget::ParseIntInRange(TEXT("010"), 1, 100), 10);
	TestEqual(TEXT("zero below minimum rejected"), ULFMarketWidget::ParseIntInRange(TEXT("0"), 1, 10), -1);
	TestEqual(TEXT("above maximum rejected"), ULFMarketWidget::ParseIntInRange(TEXT("12"), 1, 10), -1);
	TestEqual(TEXT("negative rejected"), ULFMarketWidget::ParseIntInRange(TEXT("-3"), 1, 10), -1);
	TestEqual(TEXT("letters rejected"), ULFMarketWidget::ParseIntInRange(TEXT("5x"), 1, 10), -1);
	TestEqual(TEXT("empty rejected"), ULFMarketWidget::ParseIntInRange(FString(), 1, 10), -1);
	TestEqual(TEXT("huge number rejected without overflow"), ULFMarketWidget::ParseIntInRange(TEXT("99999999999999999999"), 1, 1000000000), -1);

	// Payload builders: compact JSON with the expected fields.
	const FString ListPayload = ULFMarketWidget::BuildListPayload(TEXT("lst_1"), TEXT("char_A"), TEXT("FerriteShard"), 4, 25);
	TestTrue(TEXT("list payload has listingId"), ListPayload.Contains(TEXT("\"listingId\":\"lst_1\"")));
	TestTrue(TEXT("list payload has characterId"), ListPayload.Contains(TEXT("\"characterId\":\"char_A\"")));
	TestTrue(TEXT("list payload has itemId"), ListPayload.Contains(TEXT("\"itemId\":\"FerriteShard\"")));
	TestTrue(TEXT("list payload has count and price"), ListPayload.Contains(TEXT("\"count\":4")) && ListPayload.Contains(TEXT("\"price\":25")));
	const FString BuyPayload = ULFMarketWidget::BuildBuyPayload(TEXT("lst_1"), TEXT("seller-1"), TEXT("char_B"));
	TestTrue(TEXT("buy payload has sellerUserId and buyerCharacterId"), BuyPayload.Contains(TEXT("\"sellerUserId\":\"seller-1\"")) && BuyPayload.Contains(TEXT("\"buyerCharacterId\":\"char_B\"")));
	const FString CancelPayload = ULFMarketWidget::BuildCancelPayload(TEXT("lst_1"), TEXT("seller-1"));
	TestEqual(TEXT("cancel payload"), CancelPayload, FString(TEXT("{\"listingId\":\"lst_1\",\"sellerUserId\":\"seller-1\"}")));

	// Browse parsing (publicListing() shape, cheapest-first from the backend).
	const FString BrowseJson = TEXT("{\"ok\":true,\"total\":2,\"count\":2,\"listings\":[{\"listingId\":\"lst_a\",\"sellerUserId\":\"u-1\",\"sellerCharacterId\":\"char_A\",\"itemId\":\"FerriteShard\",\"count\":4,\"price\":25,\"status\":\"open\",\"createdAt\":5},{\"listingId\":\"lst_b\",\"sellerUserId\":\"u-2\",\"sellerCharacterId\":\"char_B\",\"itemId\":\"Medkit\",\"count\":1,\"price\":30,\"status\":\"open\",\"createdAt\":6}]}");
	TArray<ULFMarketWidget::FListing> Rows;
	FString Text, Message;
	TestTrue(TEXT("browse parses"), ULFMarketWidget::ParseBrowse(BrowseJson, Rows, Text, Message));
	TestEqual(TEXT("browse row count"), Rows.Num(), 2);
	TestEqual(TEXT("browse first id"), Rows[0].ListingId, FString(TEXT("lst_a")));
	TestEqual(TEXT("browse first seller"), Rows[0].SellerUserId, FString(TEXT("u-1")));
	TestEqual(TEXT("browse first count/price"), Rows[0].Count * 1000 + Rows[0].Price, 4025);
	TestTrue(TEXT("browse row text"), Text.Contains(TEXT("1. FerriteShard x4 - 25 credits  (seller u-1)")));
	TestTrue(TEXT("browse second row text"), Text.Contains(TEXT("2. Medkit x1 - 30 credits  (seller u-2)")));
	TestTrue(TEXT("empty browse"), ULFMarketWidget::ParseBrowse(TEXT("{\"ok\":true,\"total\":0,\"listings\":[]}"), Rows, Text, Message) && Text.Contains(TEXT("No open listings")) && Rows.Num() == 0);
	TestFalse(TEXT("browse error reply"), ULFMarketWidget::ParseBrowse(TEXT("{\"ok\":false,\"error\":\"rate_limited\"}"), Rows, Text, Message));
	TestEqual(TEXT("browse error code"), Message, FString(TEXT("rate_limited")));

	// My-listings parsing: open / sold / cancelled rows keep their status.
	const FString MineJson = TEXT("{\"ok\":true,\"count\":3,\"listings\":[{\"listingId\":\"lst_a\",\"sellerUserId\":\"u-1\",\"itemId\":\"FerriteShard\",\"count\":4,\"price\":25,\"status\":\"open\"},{\"listingId\":\"lst_c\",\"sellerUserId\":\"u-1\",\"itemId\":\"Medkit\",\"count\":1,\"price\":30,\"status\":\"sold\"},{\"listingId\":\"lst_d\",\"sellerUserId\":\"u-1\",\"itemId\":\"Medkit\",\"count\":2,\"price\":20,\"status\":\"cancelled\"}]}");
	TestTrue(TEXT("my listings parse"), ULFMarketWidget::ParseMyListings(MineJson, Rows, Text, Message));
	TestEqual(TEXT("my listings row count"), Rows.Num(), 3);
	TestEqual(TEXT("my listings statuses kept"), Rows[1].Status + TEXT("/") + Rows[2].Status, FString(TEXT("sold/cancelled")));
	TestTrue(TEXT("my listings row text"), Text.Contains(TEXT("1. [open] FerriteShard x4 - 25 credits")) && Text.Contains(TEXT("2. [sold] Medkit x1 - 30 credits")));
	TestTrue(TEXT("empty my listings"), ULFMarketWidget::ParseMyListings(TEXT("{\"ok\":true,\"count\":0,\"listings\":[]}"), Rows, Text, Message) && Text.Contains(TEXT("no listings")) && Rows.Num() == 0);

	// Wallet line parsing (the market probe reads the carried Ferrite Shard count from it).
	const FString Wallet = TEXT("You: Credits 12   |   Ferrite Shard 2   |   Field Medkit 0   (listings escrow items from your pack)");
	TestEqual(TEXT("wallet credits"), ULFMarketWidget::ParseWalletCount(Wallet, TEXT("Credits")), 12);
	TestEqual(TEXT("wallet ferrite"), ULFMarketWidget::ParseWalletCount(Wallet, TEXT("Ferrite Shard")), 2);
	TestEqual(TEXT("wallet medkits"), ULFMarketWidget::ParseWalletCount(Wallet, TEXT("Field Medkit")), 0);
	TestEqual(TEXT("wallet missing label"), ULFMarketWidget::ParseWalletCount(Wallet, TEXT("Lumen Seed")), -1);
	TestEqual(TEXT("wallet no local character"), ULFMarketWidget::ParseWalletCount(TEXT("No local character yet."), TEXT("Ferrite Shard")), -1);

	// Reply parsing: ok, backend error, transport failure.
	TestTrue(TEXT("ok reply"), ULFMarketWidget::ParseMarketReply(TEXT("{\"ok\":true,\"applied\":true,\"status\":\"sold\"}"), true, Message) && Message.IsEmpty());
	TestFalse(TEXT("error reply"), ULFMarketWidget::ParseMarketReply(TEXT("{\"ok\":false,\"error\":\"same_account\",\"message\":\"you cannot buy your own listing\"}"), true, Message));
	TestEqual(TEXT("error message text"), Message, FString(TEXT("same_account: you cannot buy your own listing")));
	TestFalse(TEXT("transport failure"), ULFMarketWidget::ParseMarketReply(FString(), false, Message));
	TestEqual(TEXT("transport message text"), Message, FString(TEXT("Could not reach the backend.")));

	return true;
}

#endif
