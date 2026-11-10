# Stakeholder Responses & Statements

Responses from stakeholders on [CHIP-2025-03 Fablous: Faster Blocks for Bitcoin Cash](https://gitlab.com/0353F40E/fablous),
proposed for the November 2026 lock-in (May 2027 activation).

This outreach list combines every organisation formally asked about a Bitcoin Cash upgrade
since 2023 ([CashTokens](https://github.com/cashtokens/cashtokens/blob/master/stakeholders.md), [ABLA (adaptive block size)](https://gitlab.com/0353F40E/ebaa/-/blob/main/stakeholders.md), [VM Limits](https://github.com/bitjson/bch-vm-limits/blob/master/stakeholders.md), [BigInt](https://github.com/bitjson/bch-bigint/blob/master/stakeholders.md), [Loops](https://github.com/bitjson/bch-loops/blob/master/stakeholders.md), [Functions](https://github.com/bitjson/bch-functions/blob/master/stakeholders.md), [Bitwise](https://github.com/bitjson/bch-bitwise/blob/master/stakeholders.md), [Pay-to-Script](https://github.com/bitjson/bch-p2s/blob/master/stakeholders.md)).
Every stakeholder is first marked **Asked / no response** (✔ in that column, ✖ if unreachable). As outreach proceeds,
the tick either moves to Approve/Disapprove/Neutral or remains logged as "no response"; a row with no tick means not yet asked;
the last column records which earlier upgrades they were asked about.

First round of responses was solicited by broadcast here: https://bitcoincashresearch.org/t/2095
and later responses were solicited by directly asking using the below template.

Statements from individuals acting in their own capacity are listed under Statements.

## Request For Approval Responses

The CHIP maintainer has contacted the following stakeholders for approval of this specification, using the following
request template:

<details>

<summary><strong>Standard Approval Request Template</strong></summary>

<blockquote>

Nov 14 deadline: Faster Blocks (1-minute target) in 2027 BCH upgrade

Hello,

This is a formal request for approval from {{Organization}} regarding the May 2027 upgrade of Bitcoin Cash (BCH).

CHIP-2025-03 Faster Blocks for Bitcoin Cash has achieved the Cash Improvement Proposal (CHIP) milestones required to be locked in on November 15, 2026 and activated on May 15, 2027.

The CHIP contributors believe {{Organization}} is an important stakeholder in the Bitcoin Cash ecosystem.

Would {{Organization}} approve of activating CHIP-2025-03 Faster Blocks for Bitcoin Cash in the May 2027 Upgrade to Bitcoin Cash (BCH)?

Please reply by **12:00 UTC on November 14, 2026** using the reply template below. Non-responses will be treated as neutral and recorded as "did not respond".

For context: this is a change to block frequency and little else. Per-block reward, difficulty, and block-size limit each scale to one tenth, so coin issuance, transaction throughput, chainwork accumulation, and the security budget are all unchanged per unit of time: the chain does the same work in the same time, delivered in ten smaller steps. The 21M supply and the halving schedule keep their original dates. Locktimes are normalized to 10-min-block units, so existing smart contracts continue to work as deployed. The proposal also includes an optional full-node API designed to support time-based policies without relying directly on a fixed number of blocks.

Support for the upgrade is currently available in the following open-source node software:

- Bitcoin Cash Node (BCHN): https://gitlab.com/bitcoin-cash-node/bitcoin-cash-node/-/merge_requests/2184
- Knuth: https://github.com/k-nuth/kth/pull/752

A temporary testnet (`tempnet`, a fork of chipnet with an earlier activation) has been running the new rules since October 15th, instructions for joining can be found here:

- https://bitcoincashresearch.org/t/tempnet-2027-chipnet-upgrade-pre-upgrade-testing/2173

Chipnet itself activates the same rules at MTP `2026-11-15T12:00Z`, so ecosystem testing on chipnet begins at lock-in and runs for about six months before mainnet activation.

    ---------- REPLY ----------

    Organization / name:
    {{Organization}}

    Decision (delete the two that don't apply):
    Approve
    Disapprove
    Abstain

    Public statement (required for Disapprove, optional otherwise):
    [I support 1 minute blocks because...]

    Name / handle and links for attribution:
    [Jane Doe, https://www.mysite.com]

    Date:
    [2026-11-10]

    ---------- END REPLY ----------

For reference:

- CHIP-2025-03 Faster Blocks for Bitcoin Cash:
  https://gitlab.com/0353F40E/fablous
- Reader's Guide (the change in one page, with the questions people most often ask and where each claim is supported):
  https://gitlab.com/0353F40E/fablous#readers-guide
- Full security analysis:
  https://gitlab.com/0353F40E/fablous/-/blob/master/security.md
- Stakeholders & Responses:
  https://gitlab.com/0353F40E/fablous/-/blob/master/stakeholders.md

Thank you,

bitcoincashautist  
Faster Blocks CHIP maintainer  
Independent contributor (https://gitlab.com/A60AB5450353F40E)

</blockquote>

</details>

Responses have been logged by the maintainer and are presented below.

Note for the tables below:
- (1) conditional (see statement)

### Node & VM Implementations

Responses from open source node and virtual machine (VM) implementations that support Bitcoin Cash.

| Stakeholder | Approve | Disapprove | Neutral | Asked / no response | Previously asked |
| --- | :---: | :---: | :---: | :---: | --- |
| [AlbaDsl](https://github.com/albaDsl/alba-dsl) | | ✔ (1) | | | 2026 |
| [BCHD](https://bchd.cash/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [Bitcoin Cash Node (BCHN)](https://bitcoincashnode.org/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [Flowee](https://flowee.org/products/hub/) | | ✔ | | | 2023, 2024, 2025, 2026 |
| [Rapids](https://codeberg.org/JohnGalt/rapids/) | | | | ✔ | |
| [Knuth](https://kth.cash/) | ✔ | | | | 2023, 2024, 2025, 2026 |
| [Libauth](https://libauth.org/) | | | | ✔ | 2023, 2024, 2025, 2026 |

### Wallets

Responses from wallets that support Bitcoin Cash.

| Stakeholder | Approve | Disapprove | Neutral | Asked / no response | Previously asked |
| --- | :---: | :---: | :---: | :---: | --- |
| [Atomic Wallet](https://atomicwallet.io/) | | | | | 2023, 2025, 2026 |
| [bchwallet](https://github.com/gcash/bchwallet) | | | | ✔ | 2023, 2025, 2026 |
| [Bitcoin.com Wallet](https://wallet.bitcoin.com/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [Bitpie](https://bitpie.com/) | | | | | 2023, 2025, 2026 |
| [BlockParty Wallet](https://blockparty.sh/) | | | | ✖ | 2023, 2025, 2026 |
| [Cake Wallet](https://cakewallet.com/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [CashAddress.org](https://cashaddress.org/) | | | | ✔ | 2023, 2025, 2026 |
| [Cashonize](https://cashonize.com/) | ✔ | | | | 2024, 2025, 2026 |
| [Cashual Wallet](https://gitlab.com/monsterbitar/cashual-wallet) | ✔ | | | | 2023, 2024, 2025, 2026 |
| [Coin Wallet](https://coin.space/) | ✔ | | | | 2023, 2024, 2025, 2026 |
| [Coinomi](https://www.coinomi.com/) | | | | | 2023, 2025, 2026 |
| [CoolWallet](https://www.coolwallet.io/) | | | | | 2026 |
| [Crypto.com DeFi Wallet](https://crypto.com/defi-wallet) | | | | | 2025, 2026 |
| [Cwallet](https://cwallet.com/) | | | | | 2023, 2025, 2026 |
| [Edge](https://edge.app/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [Electron Cash](https://electroncash.org/) | ✔ | | | | 2023, 2024, 2025, 2026 |
| [Ellipal Wallet](https://www.ellipal.com/) | | | | | 2025, 2026 |
| [Exodus](https://www.exodus.com/) | | | | | 2023, 2025, 2026 |
| [Flowee Pay](https://flowee.org/products/pay/) | | ✔ | | | 2023, 2024, 2025, 2026 |
| [FullStack.Cash](https://fullstack.cash/) | | | ✔ | | 2023, 2024, 2025, 2026 |
| [Guarda](https://guarda.com/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [imToken](https://token.im/) | | | | | 2023, 2025, 2026 |
| [Jaxx Liberty](https://jaxx.io/) | | | | | 2023 |
| [KeepKey](https://shapeshift.com/keepkey) | | | | ✖ | 2023, 2025, 2026 |
| [Keevo Wallet](https://www.keevowallet.com/) | | | | | 2026 |
| [Komodo Wallet](https://komodoplatform.com/) | | | | | 2025, 2026 |
| [Ledger](https://www.ledger.com/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [Lumi](https://lumiwallet.com/) | | | | | 2023 |
| [Melis](https://www.melis.io/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [MetaMask](https://metamask.io/) | | | | | 2023, 2025, 2026 |
| [Mobi](https://www.mobi.me/) | | | | | 2023 |
| [Neutrino Wallet](https://neutrino.cash/) | | | | ✔ | 2023, 2025, 2026 |
| [OneKey](https://onekey.so/) | | | | | 2026 |
| [Opal Wallet](https://opalwallet.cash) | | | | ✔ | 2025, 2026 |
| [OPTN](https://www.optnlabs.com/) | | | | ✔ | 2026 |
| [Paytaca](https://www.paytaca.com/) | ✔ | | | | 2023, 2024, 2025, 2026 |
| [PurelyPeer](https://purelypeer.cash/) | ✔ | | | | 2026 |
| [SafePal](https://safepal.com/) | | | | | 2025, 2026 |
| [Satochip](https://satochip.io/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [Selene Wallet](https://selene.cash/) | ✔ (1) | | | | 2024, 2025, 2026 |
| [Stack Wallet](https://stackwallet.com/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [StrongCoin](https://strongcoin.com/) | | | | | 2023 |
| [Tangem](https://tangem.com/) | | | | | 2025, 2026 |
| [TotalSig](https://www.totalsig.com/) | | | | | 2025, 2026 |
| [Trezor](https://trezor.io/) | | | | ✖ | 2023, 2024, 2025, 2026 |
| [Trust Wallet](https://trustwallet.com/) | | | | ✔ | 2023, 2025, 2026 |
| [Trustee Plus](https://trusteeglobal.com/) | | | | | 2023, 2025, 2026 |
| [Unstoppable Wallet](https://unstoppable.money/) | | | | | 2023, 2025, 2026 |
| [West Wallet](https://westwallet.io/) | | | | | 2023, 2025, 2026 |
| [WH Cypher](https://www.whalesheaven.com/whcypher) | | | | | 2023 |
| [XO.cash](https://xo.cash/) | ✔ | | | | 2025, 2026 |

### Projects & Industry

Responses from exchanges, services, developer tooling, and other projects and businesses that support Bitcoin Cash.

| Stakeholder | Approve | Disapprove | Neutral | Asked / no response | Previously asked |
| --- | :---: | :---: | :---: | :---: | --- |
| [1KBCH](https://1kbch.com/) | ✔ | | | | 2026 |
| [2Miners](https://2miners.com/) | | | | | 2026 |
| [365 Cash](https://365cash.co/) | | | | | 2023 |
| [3xpl](https://3xpl.com/) | | | | ✔ | 2024, 2025, 2026 |
| [58 Opals](https://58opals.com) | | | | ✔ | 2025, 2026 |
| [A Fifth of Gaming](https://afifthofgaming.com/) | ✔ | | | | 2025, 2026 |
| [Accept Bitcoin Cash Initiative](https://acceptbitcoin.cash/) | | | | | 2023, 2025, 2026 |
| [ActorForth](https://github.com/ActorForth/ActorForth) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [Alagoria](https://alagoria.com/) | | | | | 2023, 2025 |
| [ALFAcoins](https://www.alfacoins.com/) | | | | | 2023, 2025, 2026 |
| [Alfatop](https://alfa.top/) | | | | | 2023 |
| [All IN APE](https://ph.all-in-ape.com/shop/) | ✔ | | | | 2026 |
| [Allodium](https://allodium.is/) | ✔ | | | | 2023, 2024 |
| [Amagi Finance](https://amagi.finance/) | | | | ✔ | 2025, 2026 |
| [Antpool](https://www.antpool.com/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [Anycoin Direct](https://anycoindirect.eu/) | | | | | 2025, 2026 |
| [AnyHedge](https://anyhedge.com/) | ✔ | | | | 2023, 2024, 2025, 2026 |
| [Anypay](https://anypayx.com/) | | | | | 2023 |
| [APMEX](https://www.apmex.com/) | | | | | 2025, 2026 |
| [Aptissio](https://www.aptissio.com/) | | | | ✔ | 2024, 2025, 2026 |
| [ArzPaya](https://arzpaya.com/) | | | | | 2023, 2025, 2026 |
| [AscendEX](https://ascendex.com/) | | | | | 2023, 2025, 2026 |
| [Atani](https://atani.com/) | | | | | 2025 |
| [AtomicDEX](https://atomicdex.io/) | | | | | 2023 |
| [awesomebitcoin.cash](https://awesomebitcoin.cash/) | ✔ (1) | | | | 2023, 2024, 2025, 2026 |
| [Azbit](https://azbit.com/) | | | | | 2025, 2026 |
| [B2BinPay](https://b2binpay.com/) | | | | | 2023, 2025, 2026 |
| [B2BX](https://www.b2bx.exchange/) | | | | | 2023 |
| [badgers.cash](https://badgers.cash) | | | | ✔ | 2025, 2026 |
| [Bake](https://bake.io/) | | | | | 2025, 2026 |
| [Ballet Global](https://www.ballet.com/) | | | | ✔ | 2025, 2026 |
| [Basepoker](https://basepoker.com/) | | | | | 2026 |
| [BasicSwap](https://basicswapdex.com/) | | | | | 2025, 2026 |
| [BCH Blaze](https://x.com/bchblaze) | ✔ | | | | 2026 |
| [BCH Bliss](https://www.bliss.cash/) | ✔ | | | | 2025, 2026 |
| [BCH BULL](https://bchbull.com/) | ✔ | | | | 2023, 2024, 2025, 2026 |
| [BCH Bullet](https://thebchbullet.substack.com/) | ✔ | | | | 2026 |
| [BCH DevSuite](https://devsuite.actorforth.org/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [BCH Guru](https://bch.guru/) | | | | ✔ | 2024, 2025, 2026 |
| [BCH Latam](https://www.instagram.com/bchlatam/) | ✔ | | | | 2023, 2025, 2026 |
| [BCH PUMP](https://bchpump.cash/) | ✔ | | | | 2026 |
| [BCH-1](https://bch-1.org/) | ✔ | | | | 2026 |
| [BCH-Cockpit](https://github.com/hosseinzoda/bchcockpit) | ✔ | | | | 2026 |
| [bch-rpc-explorer](https://github.com/sickpig/bch-rpc-explorer) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [BCH.games](https://bch.games/) | | | | ✔ | 2023, 2025, 2026 |
| [bch.info](https://bch.info/) | | | ✔ | | 2023, 2024, 2025, 2026 |
| [BCHExplorer.info](https://bchexplorer.info/) | ✔ | | | | 2025, 2026 |
| [BCHNinja](https://bch.ninja/) | ✔ (1) | | | | 2024, 2025, 2026 |
| [BCHWorks.com](https://bchworks.com/) | ✔ (1) | | | | 2023, 2025, 2026 |
| [BCMR Generator](https://github.com/mr-zwets/bcmr-generator) | ✔ | | | | 2025, 2026 |
| [BCMR Indexer](https://github.com/paytaca/bcmr-indexer) | ✔ | | | | 2025, 2026 |
| [BenSwap](https://benswap.cash/) | | | | | 2023, 2025, 2026 |
| [BEQUANT](https://bequant.io/) | | | | | 2025, 2026 |
| [bestbchwallets.com](https://www.bestbchwallets.com/) | ✔ | | | | 2023, 2025, 2026 |
| [BestRate](https://bestrate.org/) | | | | | 2023 |
| [Bibox](https://www.bibox.com) | | | | | 2025, 2026 |
| [Biconomy](https://www.biconomy.com/) | | | | | 2025, 2026 |
| [BiggestLab](https://biggestlab.io) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [BigONE](https://bigone.com/) | | | | | 2026 |
| [Binance](https://www.binance.com/) | | | | ✔ | 2023, 2025, 2026 |
| [BingX](https://bingx.com/) | | | | | 2025, 2026 |
| [BISON](https://bisonapp.com/) | | | | | 2025, 2026 |
| [Bit.com](https://www.bit.com/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [Bitauth IDE](https://ide.bitauth.com) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [Bitauth.com](https://bitauth.com) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [Bitbank](https://bitbank.cc/) | | | | | 2025, 2026 |
| [Bitbuy](https://bitbuy.ca/) | | | | | 2025, 2026 |
| [BitCANN](https://github.com/BitCANN/bitcann-contracts) | | | | ✔ | 2026 |
| [Bitcart](https://bitcart.ai/) | | | ✔ | | 2023, 2024, 2025, 2026 |
| [Bitcash](https://github.com/pybitcash/bitcash) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [BitCats Heroes Club](https://bitcatsheroes.club/) | ✔ | | | | 2025, 2026 |
| [Bitcoin Cash Arequipa Educational Portal](https://t.me/bcharequipa) | ✔ | | | | 2026 |
| [Bitcoin Cash Argentina](https://bitcoincashargentina.com/) | ✔ | | | | 2024, 2025, 2026 |
| [Bitcoin Cash City](https://bchcity.com) | | | | | 2025, 2026 |
| [Bitcoin Cash Explorer](https://explorer.salemkode.com/) | | | | | 2025, 2026 |
| [Bitcoin Cash Podcast](https://bitcoincashpodcast.com/) | ✔ | | | | 2023, 2024, 2025, 2026 |
| [Bitcoin Cash Transaction Aquarium](https://aquarium.cash/) | | | | ✔ | |
| [Bitcoin Cash TV](https://bitcoincashtv.com/) | | | | ✔ | 2025, 2026 |
| [Bitcoin Group SE](https://bitcoingroup.com/) | | | | | 2025, 2026 |
| [Bitcoin India](https://bitcoin-india.org/) | | | | | 2025, 2026 |
| [Bitcoin Jason](https://jasonbch.com/) | | | | ✖ | 2024 |
| [Bitcoin.com](https://bitcoin.com/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [Bitcoin.de](https://www.bitcoin.de/) | | | | | 2023, 2025, 2026 |
| [Bitcoin.TM](https://bitcoin.tm/) | | | | | 2026 |
| [BitcoinCash.org](https://bitcoincash.org/) | | | | ✔ | 2023, 2025, 2026 |
| [BitcoinCashClient](https://github.com/david-shattuck/BitcoinCashClient) | ✔ | | | | 2025, 2026 |
| [BitcoinCashPool](https://bitcoincashpool.org/) | | | | ✔ | |
| [BitcoinCashResearch.org](https://bitcoincashresearch.org/) | | | | | 2023, 2024, 2025, 2026 |
| [BitcoinCashStandards.org](https://bitcoincashstandards.org/) | | | | | 2026 |
| [BitcoinFees.cash](https://bitcoinfees.cash/) | | | | | 2023, 2025, 2026 |
| [BitcoinOutLoud](https://www.youtube.com/@BitcoinOutLoud) | | | | ✔ | 2025, 2026 |
| [BitcoinVN](https://bitcoinvn.io/) | ✔ | | | | 2023, 2025, 2026 |
| [Bitdeer](https://www.bitdeer.com/) | | | | | 2023, 2025, 2026 |
| [Bitexen](https://www.bitexen.com/) | | | | | 2023, 2025, 2026 |
| [Bitfinex](https://www.bitfinex.com/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [BitFlyer](https://bitflyer.com/) | | | | | 2023, 2025, 2026 |
| [BitGet](https://www.bitget.com/) | | | | | 2025, 2026 |
| [BitGlobal](https://www.bitglobal.com/) | | | | | 2023, 2025, 2026 |
| [BitGo](https://www.bitgo.com/) | | | | | 2025, 2026 |
| [Bitgree](https://www.bitgree.com/) | | | | ✔ | 2025, 2026 |
| [Bithumb](https://www.bithumb.com/) | | | | ✖ | 2023, 2024, 2025, 2026 |
| [BitIRA](https://www.bitira.com/) | | | | | 2025, 2026 |
| [Bitjson.com](https://bitjson.com/) | | | | ✔ | 2025, 2026 |
| [Bitkub](https://www.bitkub.com/) | | | | | 2025, 2026 |
| [BitMart](https://www.bitmart.com/) | | | | | 2025, 2026 |
| [BitMEX](https://www.bitmex.com/) | | | | | 2023, 2025, 2026 |
| [BitOasis](https://bitoasis.net/) | | | | | 2025, 2026 |
| [BitoPro](https://www.bitopro.com/) | | | | | 2025, 2026 |
| [Bitpanda](https://www.bitpanda.com/) | | | | | 2023, 2025, 2026 |
| [BitPay](https://bitpay.com/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [Bitrequest](https://www.bitrequest.io/) | | | | | 2025, 2026 |
| [Bitrue](https://www.bitrue.com/) | | | | | 2025, 2026 |
| [Bitso](https://bitso.com/) | | | | | 2023, 2025, 2026 |
| [Bitspay](https://www.bitspay.io/) | | | | ✔ | 2023 |
| [Bitstamp](https://www.bitstamp.net/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [Bitvavo](https://bitvavo.com/) | | | | | 2023, 2025, 2026 |
| [BitYard](https://www.bityard.com/) | | | | | 2023, 2024 |
| [BKEX](https://www.bkex.com/) | | | | | 2023 |
| [Blockchain Poker](https://blockchain.poker/) | | | | | 2023, 2025, 2026 |
| [Blockchain.com](https://blockchain.com/) | | | | | 2023, 2025, 2026 |
| [Blockchair](https://blockchair.com/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [BlockExplorer.one](https://blockexplorer.one/) | | | | | 2026 |
| [BlockExplorer.cash](https://blockexplorer.cash/) | | | | ✔ | |
| [BlockNG](https://blockng.money/) | | | | | 2023, 2025, 2026 |
| [Blockonomics](https://www.blockonomics.co/) | | | | ✔ | 2023, 2025, 2026 |
| [Blockpit](https://www.blockpit.io/) | | | | | 2026 |
| [Bmap.app](https://bmap.app/) | | ✔ (1) | | | 2023, 2024, 2025, 2026 |
| [BNS](https://bitbns.com/) | | | | | 2025, 2026 |
| [BTC Markets](https://www.btcmarkets.net/) | | | | | 2025, 2026 |
| [BTC.com](https://btc.com/) | | | | | 2023 |
| [BTCBOX](https://www.btcbox.co.jp/) | | | | | 2023, 2025, 2026 |
| [BTCC](https://www.btcc.com/) | | | | | 2025, 2026 |
| [BTCPOP](https://btcpop.co/) | | | | | 2023, 2024, 2025, 2026 |
| [Buda.com](https://www.buda.com/) | | | | | 2023, 2025, 2026 |
| [Bullish](https://bullish.com/) | | | | | 2025, 2026 |
| [Buy Hodl Sell](https://buyhodlsell.com/) | ✔ | | | | 2023, 2025, 2026 |
| [BVOX](https://www.bvox.com/) | | | | | 2025, 2026 |
| [Bybit](https://www.bybit.com/) | | | | | 2023, 2025, 2026 |
| [BYDFi](https://www.bydfi.com/) | | | | | 2025, 2026 |
| [Cash-Ninjas](https://ninjas.cash/) | | | | ✔ | 2024, 2025, 2026 |
| [CashAccounts](https://gitlab.com/cash-accounts) | ✔ | | | | 2023, 2024, 2025, 2026 |
| [CashChannels.org](http://cashchannels.org/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [cashflow.dev](https://cashflow.dev/) | | ✔ | | | 2026 |
| [CashFusion Red Team](https://fusionstats.redteam.cash/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [CashFusion.org](https://cashfusion.org/) | | | | ✔ | 2023, 2025, 2026 |
| [CashID.info](https://www.cashid.info/) | ✔ | | | | 2023, 2024 |
| [cashlab](https://github.com/hosseinzoda/cashlab) | ✔ | | | | 2026 |
| [CashNodes.io](https://cashnodes.io/) | | | | | 2023, 2025, 2026 |
| [cashp](https://github.com/Ekliptor/cashp) | | | | ✔ | 2025, 2026 |
| [Cashrain](https://cashrain.com/) | | | | | 2025, 2026 |
| [CashScript](https://cashscript.org/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [CashShuffle](https://cashshuffle.com/) | | | | | 2023 |
| [CashTags](https://tags.infra.cash/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [CashTokens Airdrop Tool](https://github.com/mr-zwets/airdrop-tool) | ✔ | | | | 2025, 2026 |
| [CashTokens Studio](https://cashtokens.studio/) | ✔ | | | | 2025, 2026 |
| [CashTokens.org](https://cashtokens.org/) | | | | ✔ | 2024, 2025, 2026 |
| CasualBCH Podcast | | | | ✔ | 2025, 2026 |
| [CatDex](https://vox.cash/cat) | ✔ (1) | | | | 2026 |
| [Catex](https://www.catex.io/) | | | | | 2026 |
| [Cauldron](https://www.cauldron.quest/) | ✔ | | | | 2024, 2025, 2026 |
| [Centre](https://www.centre.io/) | | | | | 2023 |
| [CEX.IO](https://cex.io/) | | | | | 2023, 2025, 2026 |
| [Chaingraph](https://chaingraph.cash/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [Chaintip](https://www.chaintip.org/) | | | | | 2023, 2025, 2026 |
| [ChangeHero](https://changehero.io/) | | | | | 2025, 2026 |
| [Changelly](https://changelly.com/) | | | | | 2023, 2025, 2026 |
| [ChangeNOW](https://changenow.io/) | | | | | 2023, 2025, 2026 |
| [CheapAir](https://www.cheapair.com/) | | | | | 2023, 2025, 2026 |
| [CheckBook.cash](https://checkbook.cash/) | | | | | 2023, 2025, 2026 |
| [Choice](https://www.choiceapp.io/) | | | | | 2025, 2026 |
| [Circle](https://www.circle.com/) | | | | | 2023, 2025, 2026 |
| [Clementine's Nightmare](https://clementinesnightmare.io/) | | | | | 2023, 2024, 2025, 2026 |
| [CloverPool](https://cloverpool.com/) | | | | | 2025, 2026 |
| [Code Valley](https://codevalley.com) | | | | ✔ | 2024, 2025, 2026 |
| [Coin ATM Radar](https://coinatmradar.com/) | | | | | 2023, 2025, 2026 |
| [Coin Center](https://www.coincenter.org/) | | | | | 2023, 2025, 2026 |
| [Coin Dance](https://cash.coin.dance/) | | | | | 2023, 2025, 2026 |
| [Coinbase](https://www.coinbase.com/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [Coinbooth](https://coinbooth.io/) | | ✔ | | | 2023, 2025, 2026 |
| [CoinCarp](https://www.coincarp.com/) | | | | | 2023, 2025, 2026 |
| [CoinChange](https://coinchange.to/) | | | | | 2023 |
| [Coincheck](https://coincheck.com/) | | | | | 2023, 2025, 2026 |
| [CoinCodex](https://coincodex.com/) | | | | | 2023, 2025, 2026 |
| [CoinCola](https://www.coincola.com/) | | | | | 2023, 2025, 2026 |
| [CoinCraddle](https://coincraddle.com/) | | | | | 2026 |
| [CoinFalcon](https://coinfalcon.com/) | | | | | 2023 |
| [CoinGate](https://coingate.com/) | | | | | 2023, 2025, 2026 |
| [CoinGecko](https://www.coingecko.com/) | | | | | 2023, 2025, 2026 |
| [CoinGigs](https://coingigs.net/) | | | | | 2023 |
| [Coinhub](https://coinhubatm.com/) | | | | | 2025, 2026 |
| [Coinify](https://www.coinify.com/) | | | | | 2023, 2025, 2026 |
| [CoinLedger](https://coinledger.io/) | | | | | 2023, 2025, 2026 |
| [CoinLoan](https://coinloan.io/) | | | | | 2023, 2025, 2026 |
| [Coinmama](https://www.coinmama.com/) | | | | | 2025, 2026 |
| [Coinmerce](https://coinmerce.io/) | | | | | 2025, 2026 |
| [Coinmetro](https://coinmetro.com/) | | | | | 2025, 2026 |
| [CoinNexus](https://coinnexus.ch/) | | | | | 2025, 2026 |
| [Coinone](https://coinone.co.kr/) | | | | | 2023, 2025, 2026 |
| [CoinoSwap](https://coinoswap.com/) | | | | | 2026 |
| [Coinpanda](https://coinpanda.io/) | | | | | 2026 |
| [CoinPayments](https://www.coinpayments.net/) | | | | | 2023, 2025, 2026 |
| [CoinRabbit](https://coinrabbit.io/) | | | | | 2023, 2025, 2026 |
| [CoinRemitter](https://coinremitter.com/) | | | | | 2023, 2025, 2026 |
| [CoinSalad](https://coinsalad.com/) | | | | | 2023 |
| [CoinSpot](https://www.coinspot.com.au/) | | | | | 2025, 2026 |
| [Coinsquare](https://www.coinsquare.com/) | | | | | 2025, 2026 |
| [Coinstash](https://coinstash.com.au/) | | | | | 2025, 2026 |
| [CoinStats](https://coinstats.app/) | | | | | 2023, 2025, 2026 |
| [CoinSwitch](https://coinswitch.co/) | | | | | 2023, 2025, 2026 |
| [CoinTracker](https://www.cointracker.io/) | | | | | 2023, 2025, 2026 |
| [CoinTracking](https://cointracking.info/) | | | | | 2023, 2025, 2026 |
| [Cointree](https://www.cointree.com/) | | | | | 2025, 2026 |
| [CoinW](https://www.coinw.com/) | | | | | 2025, 2026 |
| [CoinZoom](https://www.coinzoom.com/) | | | | | 2025, 2026 |
| [Crex24](https://crex24.com/) | | | | | 2023 |
| [Criptan](https://criptan.com/) | | | | | 2025, 2026 |
| [Crypto Tax Calculator](https://cryptotaxcalculator.io/) | | | | | 2023, 2025, 2026 |
| [Crypto.com](https://crypto.com/) | | | | | 2023, 2025, 2026 |
| [CryptoCompare](https://www.cryptocompare.com/) | | | | | 2023, 2025, 2026 |
| [CryptoKnights.games](https://cryptoknights.games) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [Cryptomus](https://cryptomus.com/) | | | | | 2025, 2026 |
| [CryptoProcessing](https://cryptoprocessing.com/) | | | | | 2026 |
| [CryptoR.AT](https://cryptor.at/) | | | | | 2025, 2026 |
| [CryptoWoo](https://www.cryptowoo.com/) | | | | | 2023, 2025, 2026 |
| [Currency.com](https://currency.com/) | | | | | 2025, 2026 |
| [Daylight Freedom Foundation](https://daylightfreedom.org) | | | | | 2025, 2026 |
| [Deepcoin](https://www.deepcoin.com/) | | | | | 2025, 2026 |
| [Deribit](https://www.deribit.com/) | | | | | 2025, 2026 |
| [Detoken](https://detoken.net/) | | | | | 2023 |
| [Developers.Cash](https://developers.cash/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [Dex-Trade](https://dex-trade.com/) | | | | | 2026 |
| [DigiFinex](https://www.digifinex.com/) | | | | | 2025, 2026 |
| [Digital Currency Group](https://dcg.co/) | | | | | 2023, 2025, 2026 |
| [Digital Surge](https://digitalsurge.com.au/) | | | | | 2025, 2026 |
| [Documentation.cash](https://documentation.cash/) | ✔ | | | | 2023, 2024, 2025, 2026 |
| [dropship.cash](https://dropship.cash) | ✔ | | | | 2026 |
| [EasyBit](https://easybit.com/) | | | | | 2025, 2026 |
| [eatBCH](https://eatbch.org/) | | | | | 2023 |
| [EDX Markets](https://edxmarkets.com/) | | | | | 2026 |
| [eGifter](https://www.egifter.com/) | | | | | 2023, 2025, 2026 |
| [Electrum-Cash NPM libraries](https://electrum-cash.gitlab.io/application/) | ✔ | | | | 2026 |
| [EmberSwap](https://www.emberswap.com/) | | | | | 2023 |
| [Emirex](https://emirex.com/) | | | | | 2025, 2026 |
| [Enter the Sphere](https://enter-the-sphere.com/) | | | | | 2023 |
| [eToro](https://www.etoro.com/) | | | | | 2023, 2025, 2026 |
| [EXMO](https://exmo.com/) | | | | | 2023, 2025, 2026 |
| [F2Pool](https://www.f2pool.com/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [Fastex](https://fastex.com/) | | | | | 2025, 2026 |
| [Flexa](https://flexa.co/) | | | | | 2025, 2026 |
| [Flipstarter.cash](https://flipstarter.cash/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [Flowee Products](https://flowee.org/products/) | | ✔ | | | 2023, 2024, 2025, 2026 |
| [FMFW.io](https://fmfw.io/) | | | | | 2025, 2026 |
| [Forward Financial](https://forwardfi.com/) | ✔ | | | | 2025, 2026 |
| [Foundry](https://foundrydigital.com/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [Fountainhead Cash](https://fountainhead.cash/) | | | | ✖ | 2023, 2024, 2025, 2026 |
| [Foxbit](https://foxbit.com.br/) | | | | | 2025, 2026 |
| [FTX](https://ftx.us/) | | | | | 2023 |
| [Fulcrum](https://github.com/cculianu/Fulcrum) | | | ✔ | | 2023, 2024, 2025, 2026 |
| [FundMe.cash](https://fundme.cash) | | | | ✔ | 2025, 2026 |
| [Future Bitcoin Cash](https://futurebitcoin.cash) | ✔ (1) | | | | 2025, 2026 |
| [Gate.com](https://gate.com/) | | | | | 2026 |
| [Gate.io](https://gate.io/) | | | | | 2023, 2025 |
| [GateHub](https://gatehub.net/) | | | | | 2025, 2026 |
| [Gemini](https://www.gemini.com/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [General Protocols](https://generalprotocols.com) | ✔ | | | | 2023, 2024, 2025, 2026 |
| [Genesis Block](https://genesisblockhk.com/) | | | | | 2023 |
| [Genesis Trading](https://genesistrading.com/) | | | | | 2023 |
| [George Donnelly](https://georgedonnelly.com/) | ✔ | | | | 2023, 2025, 2026 |
| [Giottus](https://giottus.com/) | | | | | 2026 |
| [GiveCrypto](https://givecrypto.org/) | | | | | 2023 |
| [Goblins.cash](https://goblins.cash/) | | | | | 2023, 2025, 2026 |
| [GoCrypto](https://gocrypto.com/) | | | | | 2023, 2025, 2026 |
| [Godex.io](https://godex.io/) | | | | | 2025, 2026 |
| [Googol.cash Testnet Faucet](https://tbch.googol.cash/) | ✔ | | | | 2023, 2024, 2025, 2026 |
| [GoUrl.io](https://gourl.io/) | | | | ✔ | 2023, 2025, 2026 |
| [Grayscale Investments](https://grayscale.com/) | | | | | 2023, 2025, 2026 |
| [Guardarian](https://guardarian.com/) | | | | | 2025, 2026 |
| [Guanaco.fi](https://www.guanaco.fi/) | ✔ | | | | 2026 |
| [Haskoin](https://github.com/haskoin/haskoin-core) | | | | | 2025, 2026 |
| [Haveno](https://haveno-reto.com/) | | | | | 2025, 2026 |
| [HelpMe.Cash](https://helpme.cash/) | | | | ✔ | 2023, 2025, 2026 |
| [HitBTC](https://hitbtc.com/) | | | | | 2023, 2025, 2026 |
| [Honk World](https://honk.cash/) | | | | | 2023 |
| [Hotcoin](https://www.hotcoin.com/) | | | | | 2025, 2026 |
| [Houdini Swap](https://houdiniswap.com/) | | | | | 2025, 2026 |
| [HQ Digital](https://www.hqdigital.com/) | | | | | 2023 |
| [HTX](https://www.htx.com/) | | | | | 2025, 2026 |
| [Huobi](https://www.huobi.com/) | | | | | 2023 |
| [Hur project](https://hur-project.gitlab.io/hur-freelancers/) | ✔ | | | | 2025, 2026 |
| [ICONOMI](https://www.iconomi.com/) | | | | | 2025, 2026 |
| [Independent Reserve](https://www.independentreserve.com/) | | | | | 2023, 2025, 2026 |
| [INDODAX](https://indodax.com/) | | | | | 2023, 2025, 2026 |
| [Indoex](https://www.indoex.io/) | | | | | 2026 |
| [InstaCrypto](https://instacrypto.in/) | | | | | 2025, 2026 |
| [IPFS-BCH](https://ipfs-bch.pat.mn/) | ✔ | | | | 2025, 2026 |
| [Johoe's Mempool Statistics](https://jochen-hoenicke.de/queue/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [Joystick.club](https://smart.joystick.club/) | | | | | 2023 |
| [Juungle](https://www.juungle.net/) | | | | | 2023 |
| [Kallisti.cash](https://kallisti.cash/) | ✔ (1) | | | | 2025, 2026 |
| [Kanga Exchange](https://kanga.exchange/) | | | | | 2026 |
| [Karsha Exchange](https://karsha.biz/) | | | | | 2023, 2025, 2026 |
| [Keys4Coins](https://www.keys4coins.com/) | | | | | 2023, 2025, 2026 |
| [KickEx](https://kickex.com/) | | | | | 2026 |
| [Knuth Libraries](https://github.com/k-nuth) | ✔ | | | | 2023, 2024, 2025, 2026 |
| [Koinly](https://koinly.io/) | | | | | 2023, 2025, 2026 |
| [Konk](https://konk.market/) | | | | ✔ | 2026 |
| [Korbit](https://www.korbit.co.kr/) | | | | | 2023, 2025, 2026 |
| [Kraken](https://kraken.com/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [Kryptex Pool](https://pool.kryptex.com/) | | | | | 2026 |
| [KuCoin](https://www.kucoin.com/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [Lamassu](http://lamassu.is) | | | | | 2025, 2026 |
| [LATOKEN](https://latoken.com/) | | | | | 2026 |
| [Launchpad IP](https://launchpadip.com/) | | | | | 2023, 2025, 2026 |
| [Lazyfox.io](https://lazyfox.io/) | | | | | 2023 |
| [LBank](https://www.lbank.info/) | | | | | 2023, 2025, 2026 |
| [LetsExchange](https://letsexchange.io/) | | | | | 2023, 2025, 2026 |
| [Life Labs HTMA](https://lifelabshtma.com/) | | | | ✔ | 2025, 2026 |
| [Liquid](https://www.liquid.com/) | | | | | 2023 |
| [Living Room of Satoshi](https://www.livingroomofsatoshi.com/) | | | | | 2023, 2025, 2026 |
| [LMAX Digital](https://www.lmaxdigital.com/) | | | | | 2025, 2026 |
| [LocalCoinSwap](https://localcoinswap.com/) | | | | | 2026 |
| [LocalCryptos](https://localcryptos.com/) | | | | | 2023 |
| [Luno](https://www.luno.com/) | | | | | 2023, 2025, 2026 |
| [Lykke](https://www.lykke.com/) | | | | | 2025, 2026 |
| [Mainnet.cash](https://mainnet.cash/) | ✔ | | | | 2023, 2024, 2025, 2026 |
| [MarketCap.cash](https://www.marketcap.cash/) | | | | | 2023 |
| [Matrixport](https://www.matrixport.com/) | | | | | 2023, 2025, 2026 |
| [Maxbit Digital Asset](https://www.maxbit.com/) | ✔ | | | | 2026 |
| [MAX Exchange](https://max.maicoin.com/) | | | | | 2025, 2026 |
| [Maxme](https://www.maxme.co.th/) | ✔ | | | | 2026 |
| [Meep](https://github.com/gcash/meep) | | | | | 2023, 2025, 2026 |
| [Melroy's BCH Explorer](https://explorer.melroy.org) | | | ✔ | | 2024, 2025, 2026 |
| [Member.cash](https://member.cash/) | | | | | 2023 |
| [Memo Technology, Inc.](https://memo.cash/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [Menufy](https://www.menufy.com/) | | | | | 2023, 2025, 2026 |
| [Mercado Bitcoin](https://www.mercadobitcoin.com.br/) | | | | | 2025, 2026 |
| [MERCATOX](https://mercatox.com/) | | | | | 2025, 2026 |
| [Mercuryo](https://mercuryo.io/) | | | | | 2023, 2025, 2026 |
| [MEXC](https://www.mexc.com/) | | | | | 2023, 2025, 2026 |
| [Mining-Dutch](https://www.mining-dutch.nl/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [minisatoshi.cash](https://minisatoshi.cash/) | ✔ | | | | 2025, 2026 |
| [MoonPay](https://www.moonpay.com/) | | | | | 2023, 2025, 2026 |
| [Moria Protocol](https://www.moria.money/) | ✔ | | | | 2025, 2026 |
| [Mudrex](https://mudrex.com/) | | | | | 2025, 2026 |
| [Mullvad](https://mullvad.net/) | | | | | 2023, 2025, 2026 |
| [N.exchange](https://n.exchange/) | | | | | 2023, 2025, 2026 |
| [Namecheap](https://www.namecheap.com/) | | | | | 2023, 2025, 2026 |
| [NanoGPT](https://nano-gpt.com/) | ✔ | | | | 2026 |
| [Ndax](https://ndax.io/) | | | | ✔ | 2025, 2026 |
| [NeonDaThal](https://www.youtube.com/@NeonDaThal/) | | | | ✔ | 2025, 2026 |
| [Netcoins](https://netcoins.ca/) | | | | | 2023, 2025, 2026 |
| [Newegg](https://www.newegg.com/) | | | | | 2025, 2026 |
| [Newton](https://www.newton.co/) | | | | | 2025, 2026 |
| [Nexo](https://nexo.io/) | | | | | 2023, 2025, 2026 |
| [nft.storage](https://nft.storage/) | | | | | 2025, 2026 |
| [NFTRarity.cash](https://nftrarity.cash/) | | | | | 2023, 2025, 2026 |
| [NiceHash](https://www.nicehash.com/) | | | | | 2025, 2026 |
| [Nominex](https://nominex.io/) | | | | | 2025 |
| [NovaDAX](https://www.novadax.com.br/) | | | | | 2025, 2026 |
| [NOWPayments](https://nowpayments.io/) | | | | | 2023, 2025, 2026 |
| [Oasis](https://oasis.cash/) | | | | | 2023 |
| [OceanEx](https://oceanex.pro/) | | | | | 2026 |
| [OKLink](https://oklink.com/) | | | | | 2026 |
| [OKX](https://www.okx.com/) | | | | ✖ | 2023, 2024, 2025, 2026 |
| [One.Surgery](https://one.surgery/) | | | | ✔ | 2023, 2025, 2026 |
| [ONUS](https://goonus.io/) | | | | | 2025, 2026 |
| [Opal Base](https://github.com/58opals/OpalBase) | | | | ✔ | 2025, 2026 |
| [OpenCashDAO](https://github.com/OpenCashDAO/opencashdao-contracts) | | | | ✔ | 2026 |
| [OpenTokenRegistry](https://otr.cash/) | | | | ✔ | 2024, 2025, 2026 |
| [Oracles.cash](https://oracles.cash/) | ✔ | | | | 2023, 2024, 2025, 2026 |
| [Overbit](https://www.overbit.com/) | | | | | 2023 |
| [Ownrare.art](https://ownrare.art/) | | | | | 2023 |
| [P2B](https://p2pb2b.com/) | | | | | 2025, 2026 |
| [Pagcripto](https://www.pagcripto.com.br/) | | | | | 2023, 2025 |
| [Panmoni](https://panmoni.com/) | ✔ | | | | 2023, 2025, 2026 |
| [Paribu](https://www.paribu.com/) | | | | | 2025, 2026 |
| [ParyonUSD](https://paryonusd.com/) | ✔ | | | | 2025, 2026 |
| [PassimPay](https://passimpay.io/) | | | | | 2025, 2026 |
| [Paxos](https://paxos.com/) | | | | | 2025, 2026 |
| [Paybis](https://paybis.com) | | | | | 2025, 2026 |
| [PayButton](https://paybutton.org/) | | | | | 2023, 2025, 2026 |
| [PayPal](https://paypal.com/) | | | | | 2025, 2026 |
| [Paytaca POS](https://github.com/paytaca/paytaca-pos) | ✔ | | | | 2025, 2026 |
| [Pepi](https://pepi.cash/) | | | | ✔ | 2025, 2026 |
| [Permissionless Software Foundation](https://psfoundation.cash/) | | | ✔ | | 2023, 2024, 2025, 2026 |
| [Phemex](https://phemex.com/) | | | | | 2023, 2025, 2026 |
| [photons](https://vox.cash/energy) | ✔ (1) | | | | 2026 |
| [Pionex](https://www.pionex.com/) | | | | | 2025, 2026 |
| [Plisio](https://plisio.net/) | | | | | 2023, 2025, 2026 |
| [Plus500](https://www.plus500.com/) | | | | | 2025, 2026 |
| [Poloniex](https://poloniex.com/) | | | | | 2023, 2025, 2026 |
| [Pompler](https://pompler.com/) | | | | | 2023 |
| [Poolin](https://www.poolin.com/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [Poolside Puffers](https://puffers.cash/) | | | | | 2025, 2026 |
| [Pos.cash](https://github.com/softwareverde/pos-cash) | | | | ✔ | 2023, 2025, 2026 |
| [PrimeXBT](https://primexbt.com/) | | | | | 2023, 2025, 2026 |
| [ProBit](https://www.probit.com/) | | | | | 2023, 2025, 2026 |
| [Prompt.cash](https://prompt.cash/) | | | | ✔ | 2023, 2025, 2026 |
| [Publish0x](https://www.publish0x.com/) | | | | | 2023, 2025, 2026 |
| [Purse](https://purse.io/) | | | | | 2023, 2025, 2026 |
| [python-bitcoincash](https://github.com/dagurval/python-bitcoincash) | ✔ | | | | 2023, 2024, 2025, 2026 |
| [r/BCHCashTokens](https://www.reddit.com/r/BCHCashTokens/) | | | | | 2025, 2026 |
| [r/bitcoincash](https://www.reddit.com/r/bitcoincash/) | | | | | 2025, 2026 |
| [r/btc](https://www.reddit.com/r/btc/) | | | | | 2025, 2026 |
| [r/cashtokens](https://www.reddit.com/r/cashtokens/) | | | | | 2025, 2026 |
| [RamNode](https://ramnode.com/) | | | | | 2025, 2026 |
| [rbch](https://github.com/Rucknium/rbch) | | | | ✔ | 2023, 2025, 2026 |
| [Read.cash](https://read.cash/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [Reku](https://reku.id/) | | | | | 2025, 2026 |
| [Revoke](https://revoke.cash/) | | | | ✔ | 2023 |
| [Revolut](https://www.revolut.com/) | | | | | 2025, 2026 |
| [Riften Labs](https://www.riftenlabs.com/) | ✔ | | | | 2025, 2026 |
| [Robinhood](https://robinhood.com/) | | | | | 2025, 2026 |
| [Rocketr](https://rocketr.net/) | | | | | 2023, 2025, 2026 |
| [Rostrum](https://gitlab.com/bitcoinunlimited/rostrum) | ✔ | | | | 2023, 2024, 2025, 2026 |
| [rust-bitcoincash](https://gitlab.com/rust-bitcoincash/rust-bitcoincash/) | ✔ | | | | 2023, 2024, 2025, 2026 |
| [SAFAs](https://vox.cash/) | ✔ (1) | | | | 2026 |
| [SatoshiDice](https://satoshidice.com/) | | | | ✔ | 2023, 2025, 2026 |
| [ScanToPay.cash](https://scantopay.cash/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [ShapeShift](https://shapeshift.com/) | | | | ✖ | 2023, 2025, 2026 |
| [Shinobi Art Engine](https://github.com/cashninjas/shinobi-art-engine) | | | | ✔ | 2025, 2026 |
| [SideShift.ai](https://sideshift.ai/) | | | | | 2023, 2024, 2025, 2026 |
| [SIGMAPOOL](https://sigmapool.com/) | | | | | 2023, 2025, 2026 |
| [SimpleFX](https://simplefx.com/) | | | | | 2023, 2025, 2026 |
| [SimpleSwap](https://simpleswap.io/) | | | | ✔ | 2023, 2025, 2026 |
| [SmartBCH](https://smartbch.org/) | | | | | 2023, 2025, 2026 |
| [SmartScan](https://www.smartscan.cash/) | | | | | 2023 |
| [SmartSwap](https://smartswap.fi/) | | | | | 2023 |
| [SolidCash](https://solidcash.org/) | ✔ | | | | |
| [SolidSwap](https://solidswap.cash) | ✔ | | | | |
| [SolomonPierce](https://solomonpierce.com/) | | | | | 2023, 2025, 2026 |
| [SoloPool.org](https://solopool.org/) | | | | | 2026 |
| [Sonar](https://sonar.cash/) | | | | | 2023 |
| [SouthXChange](https://southxchange.com/) | | | | | 2023, 2025, 2026 |
| [Spedn](https://spedn.pl/) | | | | | 2023, 2025, 2026 |
| [Spice NFT Series](https://spicenft.art/) | | | | | 2025, 2026 |
| [SpiderPool](https://www.spiderpool.com/) | | | | | 2023, 2025, 2026 |
| [Stake](https://stake.com/) | | | | | 2023, 2025, 2026 |
| [Stamps.Cash](https://stamps.cash/) | ✔ | | | | 2025, 2026 |
| [StealthEX](https://stealthex.io/) | | | | | 2023, 2025, 2026 |
| [Swapin](https://www.swapin.com/) | | | | | 2023, 2025, 2026 |
| [SwapSpace](https://swapspace.co/) | | | | | 2023, 2025, 2026 |
| [SwapSwop](https://swapswop.io/) | | | | | 2023, 2025, 2026 |
| [Swapzone](https://swapzone.io/) | | | | | 2023, 2025, 2026 |
| [Sweet](https://sweet.io/) | | | | | 2023, 2025, 2026 |
| [SWFT Blockchain](https://www.swft.pro/) | | | | | 2025, 2026 |
| [SwiftFulcrum](https://github.com/58opals/SwiftFulcrum) | | | | ✔ | 2025, 2026 |
| [Swissquote](https://www.swissquote.com/) | | | | | 2025, 2026 |
| [Switchere](https://switchere.com/) | | | | | 2023, 2025, 2026 |
| [Swyftx](https://swyftx.com/) | | | | | 2025, 2026 |
| [Taiwan Bitcoin Cash (台灣比特幣現金)](https://twbitcoin.cash/) | ✔ | | | | 2025, 2026 |
| [TangoSwap](https://tangoswap.cash/) | | | | | 2023, 2025, 2026 |
| [Tapbit](https://www.tapbit.com/) | | | | | 2025, 2026 |
| [TapSwap](https://tapswap.cash) | ✔ | | | | 2025, 2026 |
| [Taxbit](https://www.taxbit.com/) | | | | | 2026 |
| [Tether](https://tether.to/) | | | | | 2023, 2025, 2026 |
| [The Giving Block](https://thegivingblock.com/) | | | | | 2023, 2025, 2026 |
| [The Real Bitcoin Cash](https://therealbitcoin.cash/) | ✔ | | | | 2026 |
| [The Real Bitcoin Club](https://therealbitcoin.club/) | | ✔ (1) | | | 2023, 2024, 2025, 2026 |
| [The Reapers](https://reapers.cash/) | | | | ✔ | 2025, 2026 |
| [The Rock Trading](https://www.therocktrading.com/) | | | | | 2023 |
| [THORSwap](https://thorswap.finance/) | | | | | 2023, 2025, 2026 |
| [Tidex](https://tidex.com/) | | | | | 2025, 2026 |
| [Tipb.ch](https://tipb.ch) | | | | ✔ | 2025, 2026 |
| [Tokenaut](https://www.tokenaut.cash/) | ✔ | | | | 2025, 2026 |
| [TokenStork](https://tokenstork.com/) | ✔ | | | | 2025, 2026 |
| [Tokocrypto](https://www.tokocrypto.com) | | | | | 2025, 2026 |
| [Toomim Bros Bitcoin Mining Concern Ltd.](https://toom.im/) | | | | ✔ | 2024 |
| [TRASTRA](https://trastra.com/) | | | | | 2023, 2025, 2026 |
| [Travala.com](https://www.travala.com/) | | | | | 2023, 2025, 2026 |
| [Trijo](https://trijo.co/) | | | | | 2025, 2026 |
| [TruBit](https://www.trubit.com/) | | | | | 2025, 2026 |
| [True Node](https://truenode.xyz/) | ✔ | | | | 2026 |
| [TxStreet](https://txstreet.com/) | | | | | 2023, 2024, 2025, 2026 |
| [Unbanked](https://unbanked.com/) | | | | | 2023 |
| [Unspent Phi](https://unspent.app/) | ✔ (1) | | | | 2024, 2025, 2026 |
| [Unspent.cash](https://unspent.cash/) | ✔ (1) | | | | 2025, 2026 |
| [Upbit](https://www.upbit.com) | | | | ✖ | 2024, 2025, 2026 |
| [Uphold](https://uphold.com/) | | | | | 2023, 2025, 2026 |
| [Uptick](https://uptick.co/) | | | | | 2023, 2025, 2026 |
| [Valour](https://valour.com/) | | | | | 2026 |
| [vegabch](https://github.com/hosseinzoda/vegabch) | ✔ | | | | 2026 |
| [Venmo](https://venmo.com/) | | | | | 2025, 2026 |
| [Verse](https://verse.bitcoin.com/) | | | | | 2023 |
| [ViaBTC](https://www.viabtc.com/) | ✔ | | | | 2023, 2024, 2025, 2026 |
| [VinDAX](https://vindax.com/) | | | | | 2026 |
| [Visionati](https://visionati.com/) | | | | ✔ | 2023, 2025, 2026 |
| [Vox.cash](https://vox.cash/) | ✔ (1) | | | | 2026 |
| [Watchtower](https://watchtower.cash/) | ✔ | | | | 2023, 2024, 2025, 2026 |
| [Wayex](https://www.wayex.com/) | | | | | 2025, 2026 |
| [WazirX](https://wazirx.com/) | | | | | 2025, 2026 |
| [Wealth99](https://www.wealth99.com/) | | | | | 2025, 2026 |
| [Wealthsimple](https://www.wealthsimple.com/) | | | | | 2025, 2026 |
| [WebMoney](https://bitcoincash.wmtransfer.com/) | | | | | 2023, 2025, 2026 |
| [WEEX](https://www.weex.com/) | | | | | 2025, 2026 |
| [WhalesHeaven](https://www.whalesheaven.com/) | | | | | 2023, 2025, 2026 |
| [whatisbitcoin.cash](https://whatisbitcoin.cash) | ✔ | | | | 2026 |
| [WhiteBIT](https://whitebit.com/) | | | | | 2023, 2025, 2026 |
| [Wirex](https://wirexapp.com/) | | | | | 2025, 2026 |
| [WOO](https://woo.org/) | | | | | 2023 |
| [WOO X](https://woox.io/) | | | | | 2025, 2026 |
| [XeggeX](https://xeggex.com/) | | | | | 2025, 2026 |
| [XT](https://www.xt.com/) | | | | | 2025, 2026 |
| [XULU.TECH](https://xulu.tech/) | ✔ (1) | | | | 2025, 2026 |
| [YoBit](https://yobit.net/) | | | | | 2026 |
| [Youhodler](https://www.youhodler.com/) | | | | | 2023, 2025, 2026 |
| [Zabo](https://zabo.com/) | | | | | 2023 |
| [Zaif](https://zaif.jp/) | | | | | 2023, 2025, 2026 |
| [ZebPay](https://zebpay.com/) | | | | | 2025, 2026 |
| [ZenLedger](https://zenledger.io/) | | | | | 2026 |

## Statements

The following public statements have been submitted in response to this CHIP.

### Approve

>1 minute blocks is an essential upgrade for BCH. Many users, including myself, constantly suffer a pain point around confirmation requiring services with unexpected & barely tolerable waiting times, need to follow up with services where confirmations don’t arrive in the window they monitor for a transaction and more. Without it, we are well behind the industry standard. 1 minute blocks is a good technical improvement, a good user improvement & it once again emphasizes BCH as committed to making the best money - the best & most usable cryptocurrency - possible.

<p align="right">&mdash;
<a href="https://bitcoincashpodcast.com/about">Jeremy</a>,
<a href="https://bitcoincashpodcast.com/">The Bitcoin Cash Podcast</a>,
<a href="https://substack.com/@thebchbullet">BCH Bullet</a>.
<a href=https://bitcoincashresearch.org/t/2095/3">(source)</a>
</p>

---

>BitcoinCash Autist has done extensive work on mapping all the benefits and fail modes of this project. I believe the architecture change is justified, with the pros far outweighing the cons. The main benefit is developers get an option like a slider to choose the level of security they want vs defaulting to 10 minutes. As he mapped, variance also adds considerable instability to Bitcoin Cash’s UX when apps do not accept 0-conf.
>
>For everything that already accepts 0-conf , nothing changes, it remains a viable path for payments, but wider crypto to be sold 0-conf is a hard sell that BCH does not have outreach resources, Its simply easier for crypto apps to accept the common standard of confirmations as security. We cannot predict whether exchanges and so on will raise or lower confirmations, but we know for sure they cannot lower them under 10 minutes under the current design.
>
>For DEFI and cross-chain applications, a 1 minute block time isn’t even fast compared to other blockchains, but it makes BCH at the range where it’s tolerable, vs 10-30 min waiting for a block. Every user that thinks BCH is too slow, is a user we lose, whilst the proposal does not ensure UX improves, it also has the double effect of apps that realize lowering the confirmation low and being safe, gets them to look at 0-conf eventually.
>
>Optionality is the real win of this proposal, and the ticks design means adjustment to the blocktime in the future will be a non-issue for Bitcoin Cash in the case there is a clear argument for raising it back again.
>
>The trade-offs are well documented in Bitcoin Cash Autists own work, these should not be ignored, for the apps again, I see far more enabled than is disabled.
>
>Furthermore, my support of this is outside of the purview of whether this is engineering work that is achievable, that is not my expertise. I am an apps layers guy.

<p align="right">&mdash;
<a href="https://bitcoincashresearch.org/u/jmasterpig">JMasterPig</a>,
<a href="https://www.bch-1.org/">BCH-1</a>.
<a href=https://bitcoincashresearch.org/t/2095/11">(source)</a>
</p>

---

>1 minute blocks is extremely conservative in the modern era by all metrics.
>
>If the code isn’t quite ready yet we can easily make it ready, we have the resources.
>
>I, Luke Pryor, APPROVE.

<p align="right">&mdash;
<a href="https://x.com/thelukepryor">Luke Pryor</a>,
Meme Master, High Priest of BCash.
<a href=https://bitcoincashresearch.org/t/2095/15">(source)</a>

---

>I am fully pro upgrade
>Hereby I vote with my name and on behalf of all my projects for the lock-in and activation of 1-min block time CHIP

<p align="right">&mdash;
<a href="https://github.com/mainnet-pat">mainnet_pat</a>,
<a href="https://github.com/mainnet-cash">mainnet-cash</a>,
<a href="https://tapswap.cash/">tapswap.cash</a>,
<a href="https://bchpump.cash/">bchpump.cash</a>, etc.
(source: private message)
</p>

---

>Approve of the concept, if implementation is ready in time.
>
>… with notes about future height nomenclature
>
>>Rather than decimal blocks going forward, interfaces could do a 10x block number increase at activatoin and retroactively convert block numbers to the new 10x format. That would greatly simplify the arithmetic by keeping block height conversion linear to genesis. To convert between pre- and post 10 min blocks would be a simple div 10, instead of a linear intercept to the activation height. Old Block New Block Tick 1 10 600 100,000 1,000,000 60,000,000 999,999 9,999,990 599,999,4…
>(https://bitcoincashresearch.org/t/wallet-default-nlocktime-practices/1878/12)
>
>And a more elaborate explanation of time systems and the advantages of height based contract logic.
>
>>On bitcoin’s two “times” This is just a follow up on comments in the thread about current wallet nLocktime practices. This is an exposition of height-based computing on bitcoin, and a potential reason it may have a renaissance in the future. The bitcoin network was bootstrapped on it’s own timestamps (blocks). The height a transaction is committed to a block is the ultimate record, and most granular record, of the time it was spent. The standard Unix timestamps in a block header would never …
>(https://bitcoincashresearch.org/t/chip-2025-03-faster-blocks-for-bitcoin-cash/1513/167)

<p align="right">&mdash;
<a href="https://github.com/2qx">2qx</a>,
<a href="https://vox.cash/">vox.cash</a>,
<a href="https://unspent.cash/">unspent.cash</a>,
<a href="https://futurebitcoin.cash/">futurebitcoin.cash</a>,
<a href="https://awesomebitcoin.cash/">awesomebitcoin.cash</a>,
<a href="https://vox.cash/cat">CatDex</a>,
<a href="https://vox.cash/energy">photons</a>,
SAFAs, etc.
<a href=https://bitcoincashresearch.org/t/2095/22">(source)</a>
</p>

---

>As an SPV user, I like faster confirmations. I don’t see the 10x header growth being an issue. With regard to the nomenclature (ticks/blocks), I don’t care how it is implemented or if it adds more complexity, as long as it works and it is clear.

<p align="right">&mdash;
<a href="https://bitcoincashresearch.org/u/jongoose69">jongoose69</a>,
"No project, just a user :smiley:".
<a href=https://bitcoincashresearch.org/t/2095/25">(source)</a>
</p>

---

>BTC has already established itself as “digital gold” “strategic reseve asset” etc. lets be frank, that wont change. However, theres still a chance for BCH to become “P2P electronic cash”, Bitcoin’s original goal which started this whole crypto industry. For that to happen BCH has to out-innovate and differentiate itself, BCH is already on the right track fixing scalability with ABLA, now it has to fix UX, and nothing is a better UX improvement than speed. I would even go as far as saying that 1min block is the beginning not the end, just look at what zcash is doing. Also, as someone running an exchange / broker, 2-3 block confirmation is pretty standard for account crediting on fastblock coins like dogecoin and yes we trust it far more than 0 block confirmation. Let me close with this Elon quote:
>
>“Ideally, Doge speeds up block time 10X, increases block size 10X & drops fee 100X. Then it wins hands down.”
>
>BCH is probably the closest to what Elon is describing, cease this opportunity!
>
>Disclosure:
>
>* Mainly a BTC holder, but still have a soft spot for BCH (yes we do exist xD)
>* Made this account just to post this.

<p align="right">&mdash;
<a href="https://x.com/maxbit_pkr">PKR</a>, founder & CEO,
<a href="https://www.maxbit.com/">Maxbit Digital Asset</a>: one of the largest SEC regulated crypto brokerage in Thailand,
<a href="https://www.maxme.co.th">Maxme</a>, one of Thailand’s largest e-wallet with over 500k MAU.
<a href="https://bitcoincashresearch.org/t/2095/26">(source)</a>
</p>

---

>Been stirring this pot at 10 minutes a block for years. Ready to stir faster.
>
>I support CHIP-2025-03: lock-in this November, activation May 2027.

<p align="right">&mdash;
<a href="https://x.com/ShadowWizardNo9">Shadow Wizard #9 (SW9)</a>,
Principal Engineer at CauldronSWAP, MoriaMoney, and RiftenLabs.
<a href="https://bitcoincashresearch.org/t/2095/135">(source)</a>
</p>

---

>I have reviewed the faster blocktimes CHIP in depth and believe that the costs and risks to **me** and **my personal projects** are well worth it to reap the benefits of the faster and more reliable block confirmations. Many of my personal projects uses transaction confirmations in ways that would be significantly improved by faster blocks, and personally I regularly use services that do not rely on 0-conf alone, and I frequently find myself waiting for confirmations much longer than the average 10 minutes of today.
>
>While I am strongly in favor of the goal of faster blocks, I do have reservation with regards to how we get there, and the CHIP proposal here is extensive and makes changes in many different systems. As such, any implementation carries higher-than-normal risk to malfunctioning and such outcomes could be catastrophic to the reputation of Bitcoin Cash and could cause impacted services like exchanges and mining pools to withdraw from our ecosystem entirely. Implementation experience and running the changes for an extended time is the single most important next step to address that concern. If that is not an option prior to lock-in, then contacting the people who built or maintained the various systems that are being changed is recommended as that calls upon their implementation experience instead.
>
>In summary, I absolutely do want faster block times, I think 1-minute is a number to go with today but I am not a subject matter expert in each of the systems that requires changing and my endorsement is therefore conditional on people with implementation and operational experience having reviewed and not found significant objections to the recommended implementation.
>
>The endorsment above is for:
>
>* [Jonathan Silverblood](https://x.com/monsterbitar)
>* [CashId](https://gitlab.com/cashid)
>* [CashAccounts](https://gitlab.com/cash-accounts)
>* [Electrum-Cash NPM libraries](https://electrum-cash.gitlab.io/application/)
>* [documentation.cash](http://documentation.cash)
>* any other project I might’ve missed that is run by me exclusively.
>
>It is explicitly **not** for the following:
>
>* [GeneralProtocols](https://generalprotocols.com/)
>* [BCH Bliss](https://bliss.cash/)

<p align="right">&mdash;
<a href="https://x.com/monsterbitar">Jonathan Silverblood</a>,
<a href="https://gitlab.com/cashid">CashId</a>,
<a href="https://gitlab.com/cash-accounts">CashAccounts</a>,
<a href="https://electrum-cash.gitlab.io/application/">Electrum-Cash NPM libraries</a>,
<a href="https://documentation.cash">documentation.cash</a>.
<a href=https://bitcoincashresearch.org/t/2095/31">(source)</a>
</p>

Follow-up:

>Since my last statement, there has been additional outreach, implementations and a tempnet. I formally approve of the fablous for lock-in this year and activation in may next year.

<p>
<a href=https://bitcoincashresearch.org/t/2095/146">(source)</a>
</p>

---

>I endorse CHIP-2025-03 Faster Blocks for the November 2026/May 2027 BCH upgrade cycle, targeting a 1 minute blocktime.
>
>I believe the benefits are clear, the tradeoffs are acceptable, and the risks are known and bounded.
>
>Faster blocks would be an essential step to improving the user experience of Bitcoin Cash in many dimensions. While 0-conf is excellent, and we should still utilize 0-conf whenever possible, Bitcoin’s fundamental design and security assumptions still ultimately rely on block confirmations.
>
>If we walk through each of BCH’s primary use cases:
>
>* P2P Cash: payer and payee are more resilient to dsproof-hostile transactions. Multiparty transactions settle more quickly with less contention.
>* DeFi: Anyone-Can-Spend UTXOs that power BCH dApps can become contested due to simple latency between users and relay nodes. Faster confirmations means less downtime for dApps that encounter this regularly occuring issue.
>* Currency exchange: both CEXes and DEXes benefit from faster confirmations. We also have heard from Maxbit, one of the largest exchanges in Thailand, signalling an industry expectation for faster confirmations. This suggests to me that CEXes may potentially consider adjusting their confirmation limits after this change - a clear win for attracting BCH liquidity and facilitating real-world use.
>* Mining: Miners are afforded more certainty in their future earnings, while also smoothing out overall variance between blocks. Smoother variance also allows better calibration for the DAA and ABLA.
>
>Almost every stakeholder can find a reason that faster blocks could benefit them.
>
>From my point of view, all technical objections have been adequately addressed, and the problem space has been thoroughly explored. I initially had reservations about SPV header growth due to potential complications with a NFC payment card usecase. I later realized that there are other ways to design such a product where that’s not an issue, dissolving the last remaining concern I had.
>
>The only barrier, as others have said, we cannot move forward if the implementation is not sound. I have confidence in our node developers’ capabilities, and if the will to upgrade is overwhelming, the community will find resources to make sure everything is developed and tested on time.
>
>The `ticks` abstraction is just the right amount of engineering on paper. However, I expect the realities of implementing such a fundamental change to legacy node software will be fraught with skeletons and dragons. Luckily, our top wizards seem to already be on top of it, with a whole upgraded spellbook to boot.
>
>My endorsement is contingent on sound implementation and a safe launch on a separate chipnet BEFORE November 15.
>
>On behalf of myself and my enterprises, I offer my approval.
>
>2026-09-20; Kallisti#159412⚖️; bitcoincash:qzvj8dvrj52fmnwcxz2dd2e2tgnmgze47u099rchsf
>
>* [Kallisti.cash](http://Kallisti.cash) (@kzKallisti, https://kallisti.io)
>* Selene Wallet, with joint approval from The Bitcoin Cash Podcast (@SeleneWallet, https://selene.cash)
>* Selene Technology LLC
>* XULU.TECH LLC (https://xulu.tech)
>* BCH Ninja (https://bch.ninja)
>
>Signature: IPD5rtayVFdhmRutpzpmC+T2OTxT83ekUwDf9p1Nsm/5MgFqCvTbZktJH8lBloFEkfCOucDHgm7hqOazSQa5T/A=
>Public Address: bitcoincash:qzvj8dvrj52fmnwcxz2dd2e2tgnmgze47u099rchsf

<p align="right">&mdash;
<a href="https://x.com/kzkallisti">kzKallisti</a>,
<a href="https://Kallisti.cash">Kallisti.cash</a>,
<a href="https://kallisti.io">kallisti.io</a>,
<a href="https://selene.cash">Selene Wallet</a>,
Selene Technology LLC,
<a href="https://xulu.tech">XULU.TECH LLC</a>,
<a href="https://bch.ninja">BCH Ninja</a>.
<a href="https://bitcoincashresearch.org/t/2095/33">(source)</a>
</p>

---

>It’s broke, and it’s past time to fix it, approve.
>
>Confirmation time is one of the main considerations new users value when choosing a blockchain to use, let’s make BCH a coin that cannot be glanced over by them.

<p align="right">&mdash;
<a href="https://bitcoincashresearch.org/u/CashDragon">CashDragon</a>,
<a href="https://realbitcoin.cash/">realbitcoin.cash</a>.
<a href="https://bitcoincashresearch.org/t/2095/39">(source)</a>

---

>I need this.
>
>I’ve read the CHIP, and all my concerns are resolved.
>
>10 min block frequency is obsolete and broken. I understand not everyone uses BCH, but whoever makes more than 1 transaction per month has faced the pain that 10 min block time brings. It’s not about making exchanges reduce number of confirmations, I’m perfectly fine with exchanges increasing number of confirmations 10x. It’s not about replacing the 0-conf payments. I still plan to use it wherever it’s supported, and continue to prefer the services that offer 0-conf payments.
>
>It’s about continuously reevaluating what’s appropriate, and making changes that make the system keep up with time. 10 min block time was appropriate and more than good enough in 2009-2015 period, and we could have left it alone if adoption continued to capture the world, especially if we had no fork. It’s not good enough today anymore. 1 min blocks are technically achievable relatively easily, and similarly like the block size increase, we should make them a reality.
>
>Bonus story, this is personal:
>My biggest issue (but definitely not the only one) I have with 10 min blocks are shitty services that expect the payment to be made on-chain in certain time limit, usually 15 minutes. You may think this is made up, but I’ve faced this multiple times, last time when topping up [bitcoin.com](http://bitcoin.com) debit Mastercard! (but that’s definitely not the only example!). Please anyone share if you’ve experienced this as well. It looks somewhat like this: When you go to make a payment, the website shows the address QR code (bonus if no amount included in QR, additional bonus if old address format), and counts down second by second from 15:00 to 00:00. The most important thing - it doesn’t recognize the transaction in the mempool, it waits for the confirmed transaction on-chain. It must be confirmed in those 15 minutes! If it’s confirmed under 15 minutes - fine, you don’t ever notice the issue. You then wait for the needed 6 confirmations it requires, and everything is fine. But if it counts down all the way to 0:00 with no transaction detected on-chain - you get transaction timed out message, and transaction is never processed! Then you need to contact the shitty support to credit your transaction manually, if they are even capable of doing this. 1 min blocks would instantly fix this! This is not about number of confirmations, it’s time to first confirmation to even detect the transaction. I’ve never heard anyone talk about this, but this was the most irritating experience I’ve ever had when using any blockchain so far! Any new user experiencing payment fail like this will disregard BCH instantly and forever.

<p align="right">&mdash;
<a href="https://bitcoincashresearch.org/u/9500">9500/devetipo/Toma</a>,
<a href="https://github.com/9500/bch-ipfs-scrape">bch-ipfs-scrape</a>.
<a href="https://bitcoincashresearch.org/t/2095/44">(source)</a>

---

>This CHIP contains engineering improvements and removes a friction point for both developers and users. It also improves security for a given hash power. To assume that the block time will remain 10 minutes for the next 100 years and that all applications going forward will be built with that assumption doesn’t make sense. If the block time will eventually become an engineering choice, the question becomes when and how we make the change.
>
>If we make the change prematurely, then we can’t guarantee that everything will be taken into account in the design. If we make the change too late, then the ecosystem and risks simply grow, and indeed we may become obsolete by not changing fast enough.
>
>I think the time is right. Five years ago, we didn’t have Starlink, AI, or DeFi on BCH. Data centers weren’t a measurable portion of GDP. Today, however, hardware and global connectivity are increasing faster than anyone in 2017 could have imagined. The decentralization risk of a miner with slow connectivity in a remote oil field has transitioned to the risk that the price of oil has changed 10% within that same time.
>
>The question of whether we need to be able to change the block time seems to be an obvious yes, and then the second question of what that time should be doesn’t seem very difficult either. Other chains have already taken the risk and proven that block times on the order of a minute work well. An orphan rate of a percentage or two is in the noise compared to market fluctuations and the cost of hardware and energy. One minute covers Earth and the Moon, and can be changed in the future in case of an issue.
>
>So the main question is the implementation and transition plan. To me, the CHIP implementation that I read seems to cover the necessary bases. Others will have to provide extreme technical implementation analysis. My main item was to ensure that we have a carefully planned-out conceptual model going forward for how we define and handle confirmation and time so that contracts and apps get exactly the security they need. We should have some kind of developer guide and roadmap for how we think about this, and maybe what we might want to add in the future.
>
>So, as mentioned, I think the timing is right and the 1 minute itself is not an issue; the key thing is the implementation and, long term, how we think about this and how we build on top of it.
>
>Other items:
>
>One thing I’d like to bring up is we always need to be considering the scenario of a global war, cut undersea cables, or solar flare which damages or balkanizes the internet. This is one risk area I would like to see some thinking and analysis on, and what our contingency plan would be if that were to happen. Would block time make a difference here? What would make a difference?

<p align="right">&mdash;
<a href="https://bitcoincashresearch.org/u/vac">vac</a>.
<a href="https://bitcoincashresearch.org/t/2095/45">(source)</a>

Maintainer response: https://bitcoincashresearch.org/t/1513/193

---

>After careful consideration, I’ve changed my opinion on CHIP-2025-03 (Faster Blocks). I now approve it.
>
>As I stated in my earlier opinion statement:
>
>>My main concern is the security represented by the first confirmation. A 1-minute first confirmation is faster, but it is not equivalent to today’s 10-minute first confirmation. At approximately the same hashrate, it represents roughly 1/10th the expected PoW. Equivalent accumulated PoW still takes approximately the same amount of time.
>
>Reading the security section of the CHIP, the questions and responses on the subject, and private conversations with @bitcoincashautist narrowed my concerns down to specific assertions I thought needed further scrutiny. So I proceeded to work out the details independently, primarily for my own understanding.
>
>Here’s what I found:
>
>The PoW arithmetic is still correct: a single 1-minute block contains 1/10th the chainwork of a 10-minute block. However, in a minority-attacker scenario it doesn’t matter, because at the same number of confirmations the reversal probability depends only on the count, not on chainwork. On the other hand, in the majority-attacker scenario it does matter: redoing the work of one 1-minute block costs 1/10th that of a 10-minute block, but the chainwork needed per minute is unchanged, so just requiring ten 1-minute block confirmations erases that difference.
>
>In the end, I realized what really mattered was whether a 1-minute block results in so much less security that even minority attackers could easily double-spend transactions with 1 confirmation. This turned out not to be the case.
>
>If anyone is interested on the analysis I did, the complete report is here:
>
>https://github.com/joemarct/bch-faster-blocks-security/blob/master/REPORT.md

<p align="right">&mdash;
<a href="https://bitcoincashresearch.org/u/joemar_taganna">Joemar Taganna</a>,
<a href="https://www.paytaca.com/">Paytaca</a>,
<a href="https://purelypeer.cash/">PurelyPeer</a>,
<a href="https://cashtokens.studio/">CashTokens Studio</a>,
<a href="https://github.com/paytaca/bcmr-indexer">BCMR Indexer</a>,
<a href="https://bchexplorer.info/">BCHExplorer.info</a>.
<a href="https://bitcoincashresearch.org/t/2095/70">(source)</a>

---

>I personally endorse CHIP-2025-03 Faster Blocks for Bitcoin Cash.
>
>Ten-minute blocks and a variance that often sees much longer waits are below the expectations of the masses. Permissionless money is the USP, but the UX needs to be much closer to fiat for any meaningful success of global money. People place convenience very highly on their priorities, and BCH should aim to meet that as best as possible while remaining decentralised permissionless money.
>
>One-minute blocks would cut that wait sharply and give a more modern first confirmation that many sites and services that cannot or do not support 0-conf transactions. The implementation offers exchanges and BCH services more granular control over their own security rules. I am convinced that for platforms that require confirmations, this extra control will lower waiting times in practice rather than only on paper.
>
>This endorsement depends on the software being ready for deployment, and see not urgent rush to deploy at the expense of careful node work, review, and testing.
>
>I also want to recognise the author, bitcoincashautist. The research, the written CHIP, and the effort to reach stakeholders are serious, detailed, and in the open. That is how a change of this size should be done.
>
>Bitcoin Cash is in a hard race, and competition, especially from fiat and centralised chains, has never been tougher. BCH has to keep adapting and improving. Although I think the larger part of that battle now lies in tooling, services and products rather than on the base layer, there are still several key improvements that can be made to improve BCH as sound money, and faster blocks is one of them.
>
>BCH also has to protect the stability that global sound money needs. This CHIP, handled with that balance, is a step forward. Thank you to everyone who has argued for it, argued against it, and stayed in the process with care and signal. This is how healthy consensus is formed.
>
>This is my personal endorsement and does not represent any other organisation or project I am affiliated with.

<p align="right">&mdash;
<a href="https://bitcoincashresearch.org/u/TheElliotPrice">Elliot Price</a>.
<a href="https://bitcoincashresearch.org/t/2095/86">(source)</a>

---

>ViaBTC Customer Support replied on 28th September 2026 to BCH Alliance reach out regarding CHIP-2025-03
>
>> Dear Elliot Price ,
>>
>>
>>
>> Thank you for contacting us.
>>
>>
>>
>> We have reviewed the proposal and support this initiative.
>>
>>
>>
>> Please keep us updated, and feel free to reach out if there are any dedicated testnets or testing tools available for pool operators in the future.
>>
>>
>>
>> Kind regards,
>>
>>
>>
>> ViaBTC Customer Support

<p align="right">&mdash;
<a href="https://www.viabtc.com/en">ViaBTC</a>.
<a href="https://bitcoincashresearch.org/t/2095/87">(source)</a>

---

>Approve / Neutral / Disapprove: **Approve** (one-minute blocks and November 2026 lock-in)
>
>Name or project: Fernando Pelliccioni - **Knuth**
>
>Statement:
>
>This is an update to my earlier statement: [CHIP-2025-03 Faster Blocks: gathering statements of support (and dissent) - #89 by fpelliccioni](https://bitcoincashresearch.org/t/chip-2025-03-faster-blocks-gathering-statements-of-support-and-dissent/2095/89)
>
>I have completed the Faster Blocks implementation in Knuth, and my node has been synchronizing and validating blocks successfully on tempnet for several days. I have also reviewed the specification and found it solid.
>
>Testing and review continue, but based on this work and experience, I now support the November 2026 lock-in as well.
>
>Thank you to BitcoinCashAutist for carrying this proposal forward, to Jeremy for giving it momentum, and to everyone contributing to the specification, implementations, testing, review, and discussion.

<p align="right">&mdash;
<a href="https://bitcoincashresearch.org/u/fpelliccioni">Fernando Pelliccioni</a>,
<a href="https://kth.cash/">kth.cash</a>.
<a href="https://bitcoincashresearch.org/t/2095/134">(source)</a>

---
>
>Changing my stance on the CHIP.
>
>I support this CHIP.
>
>I just made a transaction and got hit with a massive time spike; waiting over an hour for a single confirmation is just too much.
>
>BCH isn’t working well, and it’s frustrating. I usually operate with 0-conf transactions and haven’t really felt the impact before, but this time I did.
>
>There’s another issue: a large miner is intentionally fluctuating their hashrate to cause these delays—I suspect ViaBTC and AntPool.
>
>I also see another problem: some miners are charging exorbitant fees of 75 sat/B, which prevents transactions from getting into the current block and forces them to wait for the next one.
>
>![image](https://bitcoincashresearch.org/uploads/default/original/2X/5/53df449acf9bef415f4301279793429b59eebd97.png)

<p align="right">&mdash;
<a href="https://bitcoincashresearch.org/u/Bigplayermaster">Bigplayermaster</a>,
<a href="https://t.me/bcharequipa">Bitcoin Cash Arequipa Educational Portal</a>.
<a href="https://bitcoincashresearch.org/t/2095/102">(source)</a>
</p>

---

>Hi,
>This is my first post, I don’t know how to reply properly.
>
>I support faster blocks, I have been struggling a lot with 1h30’ waitings for gettin 1 single conf,… it its frustrating.
>I know there is a lot of fear with this one but I trust the devs and OGs that also supported this inititative.
>We need it. Newcomers who come from blockchains that gets 1 conf with 1-3 secs can’t come to bch make a cross chain swap and wait 2 hours, that’s lame, that’s horrible, feels like a scam. It causes real pain. This issue must be addressed. “hey, but 0-conf blablabla” yeah, nothing works with 0-conf and 0-conf can still be a thing, we are not eliminating that, thank you for your useless opinion.
>Even bch defi needs 1 conf to solve some conflicts. Cauldron uses 1 conf to solve when 2 swaps happen at the same time. ParyonUSD uses 12 conf to blabla… people who think that can ignore conf time make me think that they are not actively using bch… well I am, and I can’t stand 1h’30m waits for 1 conf. let’s go with it. I SUPPORT faster blocks.

<p align="right">&mdash;
<a href="https://bitcoincashresearch.org/u/LetitBit">LetitBit</a>.
<a href="https://bitcoincashresearch.org/t/2095/115">(source)</a>
</p>

---

>For ParyonUSD we’ve written [a new blogpost ](https://paryonusd.com/blog/faster-blocks): **Why We Support 1-Minute Blocks**
>
>ParyonUSD supports the CHIP by @bitcoincashautist to activate 1-Minute Blocks on Bitcoin Cash. We’ve called faster blocks likely the biggest win for DeFi on Bitcoin Cash, and we still think so.
>
>> ### Faster confirmations[#](https://paryonusd.com/blog/faster-blocks#faster-confirmations)
>>
>>
>>
>> The main reason we think 1-minute blocks are the biggest win for DeFi is race conditions. When several users act on the same contract at the same time, only one of their transactions can go through, and until the next block nobody knows for sure which one it was. With 1-minute blocks, that uncertainty clears in about a minute instead of ten.
>>
>>
>>
>> With 10-minute blocks, waiting more than half an hour for a confirmation is not uncommon: 5% of waits take that long. After the upgrade, the same 5% take more than 3 minutes, and a half-hour wait practically never happens.
>
>We also included a specific section on how our smart contracts with timelocks are impacted
>
>> ### What it means for redemptions[#](https://paryonusd.com/blog/faster-blocks#what-it-means-for-redemptions)
>>
>>
>>
>> Every ParyonUSD redemption waits 12 blocks before it can be finalized. Assuming steady hashrate, 90% of redemptions today take between about 1 and 3 hours. After the upgrade, those 12 blocks become 120 one-minute blocks (more on that below), and 90% land within about 20 minutes of the 2-hour mark.
>>
>>
>>
>> The bigger gain is what happens during that wait. Redemptions go to the loan with the lowest interest rate, and the wait gives a borrower who pays a proper rate the time to have a wrongly targeted redemption moved to the right loan. That only works if their transaction gets mined, so what protects borrowers is how many different miners find a block in that time. With 120 blocks instead of 12, nearly every sizable mining pool gets a turn, which makes it much harder to keep a transaction out.
>
>Read our full reasoning and support statement here:
>
>https://paryonusd.com/blog/faster-blocks

<p align="right">&mdash;
<a href="https://bitcoincashresearch.org/u/mathieug">MathieuG</a>,
<a href="https://paryonusd.com/">ParyonUSD.</a>.
<a href="https://bitcoincashresearch.org/t/2095/119">(source)</a>
</p>

---

>At BCH Argentina, we support CHIP-2025-03 (Faster Blocks)!
>
>Bitcoin Cash was built to be fast, affordable, and accessible to everyone. Moving from 10-minute to 1-minute blocks is another step toward that vision.
>
>Faster confirmations mean a better user experience, more opportunities for DeFi, and new possibilities for the entire BCH ecosystem.
>
>November 2026 is the proposed lock-in, with activation scheduled for May 2027. There's still time to keep testing, refining, and improving the implementation.
>
>Bitcoin Cash must keep evolving to become the world's peer-to-peer electronic cash system.
>
>Let's move BCH forward! 💚
>
>consensus.cash
>@ConsensusCash

<p align="right">&mdash;
<a href="https://www.bcharg.com/">BCH Argentina</a>.
<a href="https://bitcoincashresearch.org/t/2095/125">(source)</a>
</p>

---

> As an ecosystem supporter, a Fulcrum server operator, a founder of dropship.cash, and creator of whatiabitcoin.cash, I wholly endorse CHIP 2025-03 Faster Blocks for Bitcoin Cash.
> After reading through the incredibly thorough discussions, having one-on-one talks with other service providers and developers, and through my own evaluations, I have no concerns with the activation of this CHIP nor with the infrastructure's ability to continue operating effectively. Moreover, I believe this will be a massive improvement to our network, to average block times/difficulty adjustments, keep us further decentralized, further distribute mining, and greatly benefit end-user experience and app/contract performance.
>
> I fully expect, as devs have also mentioned, that projects I funded or contributed to will benefit greatly from this upgrade.
>
> The substantial work put in by Calin Culianu and bchautist, and many others, is inspiring and demonstrates one of BCH's many advantages over the competition: our collaboration and commitment. I can never truly express my gratitude.
>
> Once locked-in, this upgrade will be added to https://whatisbitcoin.cash/upgrade-history!
>
> -minisatoshi (whatisbitcoin.cash)

<p align="right">&mdash;
<a href="https://x.com/_minisatoshi/status/2117425381456126176">minisatoshi</a>,
<a href="https://dropship.cash">dropship.cash</a>,
<a href="https://whatisbitcoin.cash">whatisbitcoin.cash</a>.
<a href="https://bitcoincashresearch.org/t/2095/137">(source)</a>
</p>

---

>Guanaco supports CHIP-2025-03: Faster Blocks. 🦙
>
>BCH must keep evolving. Reducing the target block time from 10 minutes to 1 minute would improve the experience of waiting for confirmations and open new possibilities for Bitcoin Cash DeFi.
>
>We support lock-in this November, targeting activation in May 2027.
>
>Let’s keep building on Bitcoin Cash. 💛

<p align="right">&mdash;
<a href="https://www.guanaco.fi/">Guanaco.fi</a>.
<a href="https://bitcoincashresearch.org/t/2095/136">(source)</a>
</p>

---

>Statement on CHIP-2025-03 Faster Blocks for Bitcoin Cash, 2026-11-04
>
>**Introduction**
>
>General Protocols is a stakeholder in CHIP-2025-03 Faster Blocks for Bitcoin Cash ([ac-0353f40e / Faster Blocks for Bitcoin Cash · GitLab](https://gitlab.com/0353F40E/fablous)) (FABLOUS CHIP). We believe that it is important that all changes to the consensus rules of Bitcoin Cash are done with sufficient research, extensive review and communication with the impacted stakeholders.
>
>If research, review or outreach to stakeholders is found to be insufficient or not extensive enough, proposals should not move forward until the insufficiencies are addressed. It is not a requirement for Bitcoin Cash to ship upgrades at every lock-in or activation time, though it is desired to upgrade when upgrades are ready and in consensus.
>
>All context from our previous statement ([statements/CHIP-2025-03-Faster-Blocks-for-Bitcoin-Cash_Statement-2026-09-20.md · master · GeneralProtocols / Research / CHIPs · GitLab](https://gitlab.com/GeneralProtocols/research/chips/-/blob/master/statements/CHIP-2025-03-Faster-Blocks-for-Bitcoin-Cash_Statement-2026-09-20.md)) remains relevant and this statement updates our position based on work that has happened between then and now.
>
>**Assessment of Risks**
>
>The FABLOUS CHIP owner and a group of stakeholders have done significant work to address what we perceived as insufficient engagement with two groups: 1) critical but mostly passive stakeholders such as miners, pools, exchanges, etc., and 2) non-stakeholding technical experts. Our opinion is that there has been sufficient feedback and consideration given by both groups without significant new issues coming to light, and we have not seen evidence of significant unconsidered risks.
>
>**Implementations**
>
>Since our last statement, two BCH implementations (BCHN and Knuth) have gained FABLOUS test implementations, extensive test coverage, and a 1-minute testnet has been under active use and testing. As expected, the implementations are significantly complex, reaching across many parts of the node systems, and deserving of great scrutiny. Based on the opinions we have heard from implementers, our opinion is that implementations are expected to be in a state of quality, maturity and review that is sufficient for deployment to the BCH network in accordance with CHIP process standards.
>
>**Statement**
>
>General Protocols formally APPROVES the FABLOUS CHIP for lock-in in 2026 and activation in 2027.

<p align="right">&mdash;
<a href="https://generalprotocols.com/">General Protocols</a>.
<a href="https://bitcoincashresearch.org/t/2095/145">(source)</a>

---

>As we reach the final lock-in phase—following extensive efforts by the developer community to launch and operate the testnet, and with major nodes successfully completing synchronization—it is worth noting that there remains a substantial period (over half a year) after the lock-in phase during which the network can be further refined and tested. @joemar_taganna @emergent_reasons
>
>Taking everything into account, and considering the needs of various user groups—even though I am not a primary beneficiary—it may well be time to resolve this matter.
>
>I will continue to monitor the status of the primary BCHN node implementation and the level of support from other nodes. @cculianu
>
>As an individual investor who conducts thorough research (approaching “small whale” status)—and also representing two local e-commerce businesses, the Bitcoin Cash Taiwan community, and a small-scale project (1KBCH)—we have decided to shift our stance from “neutral” to “supportive.”
>
>Additionally, as heavy users of CashFusion, we would appreciate some clarification: will it be affected, and is anyone already working on adjustments?
>
>Wishing you all the best—let’s go (LFG)!
>
>By Gordon Lin.
>X：[比特幣現金台灣 (Bitcoin Cash Taiwan) 🇹🇼 on X: "#bitcoincash #bch Following careful research, observation, and the dedicated efforts of developers in operating the testnet. We have decided to shift our stance from "Neutral" to Supportive—and we now advocate for a lock-in this year!" / X](https://x.com/twbitcoincash/status/2118404532417761285?a=jwo7apDCole_dZ7GmpU&s=20)

<p align="right">&mdash;
<a href="https://bitcoincashresearch.org/u/1KBCH">1KBCH</a>,
<a href="https://1kbch.com/">1KBCH</a>,
<a href="https://ph.all-in-ape.com/shop/">All IN APE</a>,
<a href="https://truenode.xyz/">True Node</a>,
<a href="https://www.facebook.com/twbitcoincash/">Bitcoin Cash Taiwan</a>.
<a href="https://bitcoincashresearch.org/t/2095/147">(source)</a>

---

>BCH must continue to innovate, can not rest on its nearly non-existent laurels and certainly must develop an inclusive and welcoming community by evidencing that commitment to innovation. The industry's focus has swung away from the P2P cash vision sadly, and BCH remains a weak if still possibly extant option for reviving it down the road. And, uh, fuck the haters.

<p align="right">&mdash;
<a href="https://georgedonnelly.com/">George Donnelly</a>,
<a href="https://panmoni.com/">Panmoni</a>,
<a href="https://tokenstork.com/">TokenStork.com</a>,
<a href="https://bchworks.com/">BCHWorks.com</a>,
<a href="https://x.com/bchlatam">BCHLatam</a>.
(source: private message)
</p>

---

Riften Labs supports the CHIP-2025-03 proposal for one-minute blocks.

We expect BCH DeFi to grow significantly, much of it relying on anyone-can-spend covenants. Mempool conflicts already cause occasional transaction reversals and user confusion, a problem that will grow with adoption.

One-minute blocks won't eliminate these races, but will shorten the window for reversals, reduce the buildup of pending transactions, and give users faster feedback.

We've reviewed our contracts against the spec and found no issues, only improvements in how they track real time.

<p align="right">&mdash;
dagur,
<a href="https://app.cauldron.quest/">CauldronSWAP</a>,
<a href="https://www.moria.money/">MoriaMoney</a>,
<a href="https://www.riftenlabs.com/">RiftenLabs</a>,
<a href="https://gitlab.com/nexa/rostrum">Rostrum</a>.
(source: private message)
</p>

---

>I support shorter block times because I'm dependent on BCH for majority of my online transactions and having to wait for an hour for a confirmation have put me in unfavorable positions many times.

<p align="right">&mdash;
Damascene,
<a href="https://hur-project.gitlab.io/hur-freelancers/">Hur project</a>,
<a href="https://tbch.googol.cash/">Googol.cash Testnet Faucet</a>.
(source: private message)
</p>

---

>BitcoinVN supports the proposed one-minute block-time change in CHIP-2025-03 and approves its activation in the May 2027 Bitcoin Cash upgrade.

<p align="right">&mdash;
<a href="https://bitcoinvn.io/">BitcoinVN</a>.
(source: private message)
</p>

---

>I support 1 minute blocks because I think they will improve the user experience in a meaningful way and make Bitcoin Cash more competitive.  The benefit is clear and the downside risk is small.

<p align="right">&mdash;
JF Fyookball,
<a href="https://github.com/Electron-Cash/Electron-Cash">Electron Cash</a>.
(source: private message)
</p>

---

>I think my actions have already demonstrated my excitement for 1-minute blocks. My only concern was the technical implementation around it. However, given the information currently available, along with the confidence and endorsement from the technical side, I Strongly Approve of 1-minute blocks and hope the upgrade goes smoothly.

<p align="right">&mdash;
<a href="https://bitcoincashresearch.org/u/ABLA">ABLA</a>.
<a href="https://bitcoincashresearch.org/t/2095/166">(source)</a>
</p>

---

>nano-gpt accepts BCH payments at zero confirmations. Faster blocks get our
>customers' payments confirmed in about a minute instead of ten, which cuts
>how long a payment can theoretically be double-spent. We count time rather than blocks, so the change needs no code changes on our side.

<p align="right">&mdash;
Milan de Reede,
<a href="https://nano-gpt.com">NanoGPT</a>.
(source: private message, 2026-11-10)
</p>

### Neutral

>Stance: **NEUTRAL**
>
>As said previously, I always keep my word. Even if I don’t use the word “promise”
>
>Also on a second thought:
>
>Would it be possible to separate the tick mechanism from the change to blocktime and make it two separate changes?
>
>I mean it’s such a great invention and a great idea, we could (for example) have ticks early and then decide on the precise blocktime later.
>
>Just a suggestion.

<p align="right">&mdash;
<a href="https://bitcoincashresearch.org/u/shadowofharbringer">ShadowOfHarbringer</a>.
<a href="https://bitcoincashresearch.org/t/2095/5">(source)</a>
</p>

Maintainer response: https://bitcoincashresearch.org/t/2095/9

---

>My personal statement (not GP): Given everything that I have seen and the immense high-quality work @bitcoincashautist has put into it, 1 minute blocks are a high value change that will happen sooner or later.
>
>My conservativism is that as usual with one-way streets that involve severe consequences, there are a few more things that should be considered:
>
>* Hard-eyed attempts to break assumptions, reveal hidden costs, etc. from experts who are not necessarily in the BCH ecosystem
>* Now that the CHIP is in a very well-developed state with significant support, it’s an opportunity to have a rational conversation with businesses who are “passive” BCH stakeholders such as pools, exchanges, processors who normally wouldn’t be aware of things going on.
>* More explicit analysis of the cost-benefit of the alternative form in which block times are shortened without the tick system. Ticks are non-trivial to implement in the node, and complexity is always best avoided if it doesn’t have excellent backing. A starting point could be “Flexible would be nice, but complexity is dangerous. How much relative value do ticks have in the case that block times are never changed again?”
>
>GP and I will try to help with these under BCA’s guidance/organization if desired.
>
>If backed into a corner to make a formal statement, I guess it is ABSTAIN, but that really represents a default (that everyone should have for all CHIPs) of REJECT combined with projection of an eventual APPROVE. It is very important not to conflate an eventual endorsement with endorsement of the current CHIP. We have multiple examples of CHIPs undergoing material changes before eventual inclusion into consensus.
>
>It’s a great CHIP. Continuing the tradition of having a simultaneously solid and improving foundation under BCH’s feet. BCA is a literal legend.

<p align="right">&mdash;
<a href="https://bitcoincashresearch.org/u/emergent_reasons">emergent_reasons</a>.
<a href="https://bitcoincashresearch.org/t/2095/34">(source)</a>

Maintainer response: https://bitcoincashresearch.org/t/2095/35

---

>## Faster blocks and covenant-settled applications: evidence from DeFi, ZK, and privacy
>
>I work on CashNotes (formerly BCH Cloak), a private note transfer protocol for Bitcoin Cash. Comparing its settlement model with Zcash highlighted where block time matters for covenant applications.
>
>This is not an argument about payment UX generally. It is specifically about applications whose state transitions depend on confirmed covenant spends.
>
>## 1. Covenant spends don’t get the usual zero-conf protections
>
>BCH payments can often be accepted quickly because nodes relay [double-spend proofs](https://gitlab.com/bitcoin-cash-node/bchn-sw/bitcoincash-upgrade-specifications/-/blob/master/spec/dsproof.md) when conflicting spends appear. Bitgree, for example, [waits four seconds for a proof before accepting](https://read.cash/@bitgree/bitgree-now-uses-bitcoin-cash-double-spend-proofs-b0f864ec).
>
>But DSProof only covers transactions whose inputs are [P2PKH with SIGHASH_ALL](https://gitlab.com/bitcoin-cash-node/bchn-sw/bitcoincash-upgrade-specifications/-/blob/master/spec/dsproof.md#limitation-and-risks). The proposed [ZCE](https://github.com/bitjson/bch-zce#wallet-utxo-selection) has the same P2PKH-only constraint.
>
>Covenant spends therefore sit outside that protection: AMM swaps, contracts that verify proofs, private note transfers, and other contract state transitions. For those cases, the DSProof specification’s guidance is to [“wait for confirmation”](https://gitlab.com/bitcoin-cash-node/bchn-sw/bitcoincash-upgrade-specifications/-/blob/master/spec/dsproof.md#using-double-spend-alerts-merchant-considerations).
>
>The issue compounds when applications chain transactions, where each stage spends the output of the previous stage. If an earlier transaction is replaced, later stages disappear with it.
>
>|Block interval|1 confirmation: typical|1 in 20 waits longer than|3 chained confirmations: typical|1 in 20 waits longer than|
>| --- | --- | --- | --- | --- |
>|BCH today, 10 min|6.9 min|30 min|27 min|63 min|
>|BCH at 1 min|42 s|3.0 min|2.7 min|6.3 min|
>|Zcash today, 75 s|52 s|3.7 min|one transaction|one transaction|
>|Zcash NU7, 25 s|17 s|75 s|one transaction|one transaction|
>
>For covenant applications, the practical rule is roughly:
>
>**settlement latency ≈ number of sequential confirmed stages × block interval**
>
>There is an important distinction between confirmation count and accumulated work. The CHIP’s [security analysis](https://gitlab.com/0353F40E/fablous/-/blob/master/security.md) specifies one tenth the chainwork per block while preserving approximately the same chainwork accumulation per unit time. Ten one-minute blocks therefore accumulate approximately the work of one current ten-minute block.
>
>That means one-minute blocks provide earlier, smaller increments of confirmation rather than making ten minutes of accumulated proof of work arrive sooner.
>
>**Effect of 1-minute blocks:** strongly helpful when an application benefits from earlier confirmations; neutral where it requires the same accumulated chainwork as today.
>
>## 2. Zero-knowledge applications
>
>ZK applications can require multiple covenant transactions because verification and subsequent state transitions must fit BCH transaction and unlocking script limits.
>
>There are two ways to reduce that latency:
>
>* reduce the number of required transactions;
>* reduce the time between confirmations.
>
>New opcodes could eventually reduce transaction count, but [CHIP-2025-05](https://github.com/lightswarm124/bch-ec-arithmetic) covers secp256k1 arithmetic and [leaves pairing and STARK verification to separate proposals](https://github.com/lightswarm124/bch-ec-arithmetic#separate-proof-projects).
>
>Until then, block interval directly limits sequential covenant state transitions. A state machine that requires each parent to confirm can advance about six times per hour at ten-minute blocks versus about sixty times per hour at one-minute blocks.
>
>The main concern is orphan rate. The CHIP estimates [0.41–1.94% at one-minute blocks](https://gitlab.com/0353F40E/fablous#increased-orphan-rate).
>
>Zcash offers a useful comparison. Zakura reported roughly 30% orphan rates during testing with 25-second blocks because proofs were being verified twice. After reusing mempool verification results, the rate fell to about 3.6% ([Zakura 1.2.0](https://zakura.com/announcements/zakura-1-2-0-orphan-rate)).
>
>BCH Node already caches script validation results from mempool admission and [reuses cached results during block validation](https://gitlab.com/bitcoin-cash-node/bitcoin-cash-node/-/blob/master/src/validation.cpp).
>
>The remaining case I would like to see tested is blocks containing expensive transactions that verify proofs and that nodes have not already validated through their mempools. The CHIP considers this attack surface and argues that BCH’s VM limits and signature check limits bound worst case validation cost. It also scales maximum block size from 32 MB to 3.2 MB along with the shorter interval.
>
>Those are useful analytical arguments, but Chipnet could provide empirical evidence that validation and propagation behave as expected when blocks contain significant amounts of proof verification.
>
>**Effect of 1-minute blocks:** helpful for ZK applications because they reduce sequential settlement latency. Whether transactions requiring expensive proof verification impose a meaningful validation penalty at the shorter interval is a specific question that can be tested.
>
>## 3. Proving time
>
>Faster blocks do not make zero-knowledge proofs faster. They only reduce the confirmation delay after proving.
>
>Zcash wallet developers [report shielded proving times of roughly 142–550 ms on phones](https://zakura.com/announcements/zakura-1-4-0).
>
>That distinction matters:
>
>* if proving completes well within a minute, block time dominates user visible settlement latency;
>* if proving or batching takes several minutes, reducing block time has less impact.
>
>For a BCH application that proves quickly, a typical one confirmation wait falls from about 6.9 minutes to 42 seconds.
>
>**Effect of 1-minute blocks:** helpful when proving is already fast; increasingly neutral as proving or batching becomes the dominant source of latency.
>
>## 4. Competitive position versus Zcash
>
>Zcash currently uses [75-second blocks](https://zips.z.cash/zip-0208), giving a typical one block wait of about 52 seconds.
>
>NU7 moves to 25-second blocks and has been [live on public testnet since 5 October 2026, with mainnet targeted for 5 November](https://www.coindesk.com/tech/2026/10/05/zcash-s-25-second-blocks-go-live-on-public-testnet-ahead-of-schedule).
>
>Its proposed [Project Tachyon](https://tachyon.z.cash/overview/) would allow block producers to aggregate shielded transactions without user coordination.
>
>CashNotes uses a related model without a consensus change: users prove locally, then permissionless aggregators batch proofs and settle them through covenants. The difference is where aggregation occurs:
>
>* Zcash aggregation can settle within block production;
>* BCH aggregation may require multiple sequential covenant transactions.
>
>For a three-stage BCH settlement:
>
>* 10-minute blocks: ~27 minutes typical;
>* 1-minute blocks: ~2.7 minutes typical.
>
>That does not match a one block Zcash settlement, but it moves BCH from an order of magnitude disadvantage toward a difference of minutes.
>
>**Effect of 1-minute blocks:** clearly helpful competitively. They do not erase Zcash’s latency advantage, especially at 25-second blocks, but they substantially narrow it for covenant privacy and proof applications.
>
>## Conclusion
>
>For conventional BCH payments, faster blocks are less important because zero confirmation mechanisms already provide useful payment UX.
>
>For covenant applications, the situation is different. DSProof and proposed ZCE protections do not cover covenant spends, and many applications require sequential confirmed state transitions. In those systems, block interval becomes application latency.
>
>Moving from ten-minute to one-minute blocks would:
>
>* reduce a typical confirmation from about 6.9 minutes to 42 seconds;
>* reduce three sequential confirmations from about 27 minutes to 2.7 minutes;
>* increase confirmation dependent state update capacity from roughly 6 to 60 updates per hour;
>* substantially narrow BCH’s latency disadvantage for covenant privacy, DeFi, and ZK applications.
>
>The security tradeoff is narrower than simply saying that faster blocks provide less security. The CHIP preserves approximately the same chainwork accumulation per unit time while dividing it into ten smaller increments: one tenth the chainwork per block and one tenth the maximum block size.
>
>Its security analysis argues that most relevant properties scale with those changes. It also identifies effects that do not scale perfectly, particularly fixed network latency and the resulting propagation races.
>
>That is the part I would like to see examined adversarially and tested on Chipnet. The question is not whether ten one-minute blocks contain roughly the same accumulated work as one ten-minute block; they do. The question is whether dividing block production into smaller, more frequent increments introduces practically significant behavior that the current analysis or assumptions do not capture.
>
>### Position: neutral, but strongly interested in being convinced
>
>My incentives as an application developer point strongly toward one-minute blocks.
>
>My goal with CashNotes is to make private payments and applications using cryptographic proofs on BCH competitive with what can be built on any chain. From that perspective, reducing settlement that depends on confirmations from tens of minutes to minutes or seconds would be a significant improvement.
>
>What keeps me neutral today is narrower: I want stronger evidence that the change in block cadence and chainwork per block does not introduce a meaningful security disadvantage that outweighs those benefits.
>
>The CHIP provides a [substantial analytical case that security per unit time is preserved and it bounds several specific attack vectors](https://gitlab.com/0353F40E/fablous/-/blob/master/security.md). I would like to see that analysis subjected to adversarial review and, where possible, empirical testing, particularly around propagation, orphan behavior, and blocks containing transactions that require expensive proof verification.
>
>If that evidence supports the CHIP’s security analysis, my position would move from neutral to **strongly in favor** . The application benefits are already clear to me; the remaining question is whether the security assumptions continue to hold under adversarial conditions and workloads involving substantial proof verification.
>
>Sources are linked inline. The waiting times are closed form calculations from exponential and Erlang distributions, and I’m happy to share the script.
>
>*Disclosure: I drafted this with AI assistance, then reviewed, edited, and verified the arguments and figures against the sources linked above.*

<p align="right">&mdash;
<a href="https://github.com/bastiancarmy">Bastian</a>.
<a href="https://bitcoincashresearch.org/t/2095/113">(source)</a>
</p>

Maintainer response: https://bitcoincashresearch.org/t/2095/114

---

>I don't think this will really make a huge difference in terms of anything practical, but people seem to want this change, so who am I to oppose it. I did my duty on the BCHN side to implement what people want. I see it as adding overhead to some aspects of the network (namely we are going from ~52k headers per year to ~520k headers per year — this adds up!).
>
>I don't like the fact that the CHIP itself is confusing to read and mostly written by AI.
>
>I do think the person behind the AI, BCA, did a lot of hard thinking and hard research and hard work, however.
>
>I do think activating this should be reasonably safe, assuming BCA did not defraud us with his research.
>
>I worry a little bit that maybe the reorg assessment/risk stuff is not accurate, but cannot prove it.
>
>I hope this is a correct path for BCH.
>
>Since the social media and other noise regarding this upgrade was large, I do not want to stand in the way of it.
>
>So, I am neutral — and probably after it activates will be happy we are on 1 min blocks assuming nothing goes wrong.
>
>At least we can say we tried to modernize Bitcoin and that we are doing our duty.
>
>Hoping for the best!

<p align="right">&mdash;
<a href="https://gitlab.com/cculianu">Calin Culianu</a>,
<a href="https://gitlab.com/bitcoin-cash-node/bitcoin-cash-node">BCHN</a> lead developer,
<a href="https://github.com/cculianu/Fulcrum">Fulcrum</a> maintainer.
(source: private message)
</p>

---

>I'm in favor as long as BCHN, Fulcrum, and the BCH ecosystem don't see any performance regressions.
>The priority is getting BCH back into the top 5.

<p align="right">&mdash;
<a href="https://melroy.org">Melroy A. van den Berg</a>,
<a href="https://explorer.melroy.org">BCH Explorer</a>.

### Disapprove

>Disapprove.
>
>If it aint broke, don’t fix it.

<p align="right">&mdash;
<a href="https://github.com/rnbrady">Richard Brady</a>,
<a href="https://cashflow.dev/graph">cashflow.dev</a>,
<a href="https://coinbooth.io/">Coinbooth</a>,
<a href="https://paryonusd.com/">ParyonUSD (team member)</a>.
<a href="https://bitcoincashresearch.org/t/2095/12">(source)</a>
</p>

Maintainer response: https://bitcoincashresearch.org/t/2095/16

---

>Disapprove.
>
>In balance doesn’t seem to be a good idea.

<p align="right">&mdash;
<a href="https://bitcoincashresearch.org/u/tom">Tom Zander</a>,
<a href="https://flowee.org/">Flowee</a>.
<a href="https://bitcoincashresearch.org/t/2095/20">(source)</a>
</p>

Maintainer response: https://bitcoincashresearch.org/t/2095/21

---

>Disapprove.
>
>If it aint broke, don’t fix it.

<p align="right">&mdash;
<a href="https://bitcoincashresearch.org/u/kanat">kanat</a>.
<a href="https://bitcoincashresearch.org/t/2095/36">(source)</a>
</p>

Maintainer response: https://bitcoincashresearch.org/t/2095/37

---

>I personally use sideshift to swap BCH to USDT on a regular basis, these swaps are done within one minute as sideshift has implemented 0-conf
>
>Then i also use Trust Wallet, which does not recognize 0-conf and tx show up after one confirmation, but its because of their implementation that i do not use BCH within Trust Wallet, different block time wouldn’t change that because blocks would still be unreliable as that is the nature of mathematical variance
>
>Even if blocks would confirm between 10 seconds and two minutes that would still not make me use Trust Wallet for BCH
>
>I use cashonize with cauldron and paryon and had the most satisfying DeFi experience that is so fast and reliable with 0-conf that i can not see how faster blocks could improve that user experience
>
>I also interact with Binance regularly, not that i have an account myself, but i frequently, every single day several times, deposit USDT to merchants Binance account, I use USDT because BCH deposits are just way too slow on Binance, they require two confirmations to acknowledge the deposit
>
>Anyway nobody of the merchants that I frequently visit, which are ~20, would prefer to be paid in BCH as USDT has achieved to be the standard in Venezuela, the commerce has chosen that they want dollar pegged tokens, except if I would insist to pay with BCH then they would accept it, but why should I make them uncomfortable as I already enjoy absolute self custodial payments everywhere I go and I am grateful being able to live unbanked
>
>In Venezuela the situation is that fifty percent of merchants accept Binance and everyone is using Binance as their “wallet”
>
>I wonder what would Binance do when the block times change from ten to one minute, would they simply ramp up the deposit confirmations 10x?
>
>That is a major question for me, if Binance would not ramp it up, then it would have some kind of benefit to lower the confirmation time, but I doubt that as Binance has no interest in helping BCH, they want users to rely on their Binance Smart Chain, so if I wanted to have quick deposits of BCH i could just convert BCH on the Bitcoin Cash chain to BCH on Binance Smart Chain and then have instant payments when i go to the merchants
>
>In summary, my user experience would not improve at all by lower block confirmation times
>
>I would not experience ANY practical advantage
>
>I would want to have statements from mayor stakeholders, especially from Binance, to figure out how they would react on lower block conf times so that at least in theory there might be a benefit even if that would not affect my daily routine at all
>
>Binance has the biggest BCH wallet of any other user, they should definitely be contacted and be asked for a binding statement
>
>I am against the update as long as there is not absolute clarity that it would improve user experience more than it would hurt it
>
>Because in the end, BCH will not be Bitcoin anymore as it would not follow the white paper anymore and that is a major emotional damage as that is what the BCH community has always been fighting for, to be the “real” bitcoin would not be an argument anymore

<p align="right">&mdash;
<a href="https://therealbitcoin.club/">realbitcoinclub</a>,
<a href="https://bmap.app/">Bmap.app</a>.
<a href="https://bitcoincashresearch.org/t/2095/41">(source)</a>
</p>

Maintainer response: https://bitcoincashresearch.org/t/2095/43

---

>This argument and its author should be a show stopper.
>
>Disapprove (for now). Rationale:
>>
>>
>>
>> * code is not ready and likely to have new and exciting bugs. We can throw AI at it to catch any potential bugs but that has risks too ai is not perfect — moreover bchn has been busy with other assorted tasks.
>
>I propose that BCHN and API compatible implementations develops and releases the addition of `ticks` to its JSON-RPC interface in the near future and postpone the block time adjustment for 2028.

<p align="right">&mdash;
<a href="https://bitcoincashresearch.org/u/robchank">robchank</a>.
<a href="https://bitcoincashresearch.org/t/2095/46">(source)</a>
</p>

Maintainer response: https://bitcoincashresearch.org/t/2095/47

---

>I disapprove mainly because the implementation is not ready, but I’m also wondering if we are giving up too much of our safety margin with 1-min blocks.
>
>1. **Benefits** The user experience benefits of a lower block time, such as reduced confirmation time variance when interacting with centralized exchanges, are easy to understand. The trade-offs/downsides on the other hand are technical & economic and harder to understand and quantify.
>2. **Readiness of the implementation** I believe the BCHN implementation of this CHIP got started a bit late considering its complexity. It touches many different parts of the codebase including things that may require system level testing. Since Calin is voting against lock-in it is a no-go for me.
>3. **Rigidity of the system / safety margin** It seems to me that as the block time is lowered the rigidity of the system increases (in some respects). This makes it more sensitive to catastrophic events. Similar to how, in the old allegory, the oak falls in a storm while the flexible reeds stand. Since we want Bitcoin Cash to last hundreds of years and beyond it will face many “storms”. If a storm results in large block propagation times (relative the configured block time) for an extended period, the economic pressure on miners may lead to Bitcoin Cash splitting into two or more coins permanently.The block propagation time has a fixed latency term and a term dependent on the block size. The fixed term is the one that matters when comparing the safety margin of 1-min blocks vs 10-min blocks, since a fixed term that is a detrimental share of one minute is a 10x smaller share of 10 minutes. In case of a catastrophic failure of for example key transoceanic cables, rerouting of packets and router queuing can lead to an increase in the network latency term (increasing the RTT). If remaining network links get overloaded with the additional traffic, packet loss will increase and in turn add TCP slow-start and retransmission latency. In addition, I think that *getblocktxn/blocktx* can be seen as a node level latency term for block propagation, since the size of this request, and thus its processing time, depends on the transaction delay and the overall transaction rate, not the configured block time. As network/protocol latency increases and effective bandwidth degrades, the processing time for this request increases. This term also grows as Bitcoin Cash scales to handle larger traffic volumes.I believe we are giving up margin for catastrophic events by lowering the block time and the question is how much of it we are willing to give up and how to position ourselves relative other chains. Just because we can operate flawlessly with a given block time for an extended period of time does not mean it is the right choice for long term success. Staying relevant compared to other chains in the shorter term is an important factor to consider too, as there is a bit of a (chicken) race between chains to lower block times. One should keep in mind though that similar to Poisson-distributed blocks, disasters can arrive at any time.(Jason discusses existential risks here: [https://x.com/bitjson/status/2000944904394920082 ](https://x.com/bitjson/status/2000944904394920082))
>4. **Reversibility of the change** From a technical point of view this CHIP is reversible but socially it will be difficult and costly to later raise the block time as users/businesses may have come to depend on it.
>
>Thanks to bitcoincashautist and Calin for their excellent work!

<p align="right">&mdash;
<a href="https://bitcoincashresearch.org/u/albaDsl">albaDsl</a>,
<a href="https://github.com/albaDsl/alba-dsl">AlbaDsl & AlbaVm</a> -- Experimental Haskell based tooling for Bitcoin Cash (BCH) contract development and testing.
<a href="https://bitcoincashresearch.org/t/2095/99">(source)</a>
</p>

Maintainer response: https://bitcoincashresearch.org/t/2095/100

Follow-up discussion, considering adaptive algorithm to address the risks #3 and #4, which resulted in revised "Evaluation of Alternatives" CHIP section: https://bitcoincashresearch.org/t/1513/202
CHIP's claim is that algorithm mitigation is not needed for 1-minute target time since CHIP sees those risks as very low; however, a further future change pushing the limits would probably require such a safety valve.

---

>One-minute blocks? Not yet.
>
>CHIP-2025-03 proposes lowering Bitcoin Cash’s block interval from ten minutes to one. The problems it cites are real, but the change doesn’t eliminate them; it rescales them. In exchange, it modifies a foundational constant, adds a permanent abstraction, and shifts costs nobody has quantified yet.
>
>What I’m asking for is concrete: that it not lock in on November 15 and that it be discussed again for a future upgrade. It is not a “never”: it is a “not yet.”

Full post: https://notyet.leobeltran.com/

<p align="right">&mdash;
<a href="https://x.com/Leo_Bitcoin">Leo ₿</a>,
"Bitcoiner since 2013 • #BitcoinCash es efectivo digital • Parte de @BCHArgentina • Pódcast 👉 @LaEconomiaP2P"
<a href="https://notyet.leobeltran.com/">(source)</a>
</p>

Maintainer response: https://bitcoincashresearch.org/t/2095/123
