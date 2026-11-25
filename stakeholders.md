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

In addition to CHIP owner's outreach, Jeremy (Bitcoin Cash Podcast) set up the [consensus.cash](https://www.consensus.cash/fablous) site to help solicit responses via social media and assist the CHIP process.
Snapshot is provided for information, and data archived in CHIPs repository.

## Consensus.cash Snapshot

Snapshot on 2026-11-15, which can be reproduced [here](https://www.consensus.cash/fablous).

<p align="center"><img src="img/consensus-galaxy.png"></img></p>

Positions were:

- Strongly support: 54
- Support: 21
- Neutral: 2
- Concerned: 1
- Strongly opposed: 3
- Abstain / undecided: 2

The data is mirrored [here](extras/consensus-cash/chip-galaxy-2026-11-15.csv).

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

### Node & VM Implementations

Responses from open source node and virtual machine (VM) implementations that support Bitcoin Cash.

| Stakeholder | Approve | Disapprove | Neutral | Asked / no response | Previously asked |
| --- | :---: | :---: | :---: | :---: | --- |
| [AlbaDsl](https://github.com/albaDsl/alba-dsl) | ✔ | | | | 2026 |
| [BCHD](https://bchd.cash/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [Bitcoin Cash Node (BCHN)](https://bitcoincashnode.org/) | ✔ | | | | 2023, 2024, 2025, 2026 |
| [Flowee](https://flowee.org/products/hub/) | | ✔ | | | 2023, 2024, 2025, 2026 |
| [Rapids](https://codeberg.org/JohnGalt/rapids/) | | ✔ | | | |
| [Knuth](https://kth.cash/) | ✔ | | | | 2023, 2024, 2025, 2026 |
| [Libauth](https://libauth.org/) | ✔ | | | | 2023, 2024, 2025, 2026 |

### Wallets

Responses from wallets that support Bitcoin Cash.

| Stakeholder | Approve | Disapprove | Neutral | Asked / no response | Previously asked |
| --- | :---: | :---: | :---: | :---: | --- |
| [bchwallet](https://github.com/gcash/bchwallet) | | | | ✔ | 2023, 2025, 2026 |
| [Bitcoin.com Wallet](https://wallet.bitcoin.com/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [BlockParty Wallet](https://blockparty.sh/) | | | | ✖ | 2023, 2025, 2026 |
| [Cake Wallet](https://cakewallet.com/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [CashAddress.org](https://cashaddress.org/) | | | | ✔ | 2023, 2025, 2026 |
| [Cashonize](https://cashonize.com/) | ✔ | | | | 2024, 2025, 2026 |
| [Cashual Wallet](https://gitlab.com/monsterbitar/cashual-wallet) | ✔ | | | | 2023, 2024, 2025, 2026 |
| [Coin Wallet](https://coin.space/) | ✔ | | | | 2023, 2024, 2025, 2026 |
| [Edge](https://edge.app/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [Electron Cash](https://electroncash.org/) | ✔ | | | | 2023, 2024, 2025, 2026 |
| [Flowee Pay](https://flowee.org/products/pay/) | | ✔ | | | 2023, 2024, 2025, 2026 |
| [FullStack.Cash](https://fullstack.cash/) | | | ✔ | | 2023, 2024, 2025, 2026 |
| [Guarda](https://guarda.com/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [KeepKey](https://shapeshift.com/keepkey) | | | | ✖ | 2023, 2025, 2026 |
| [Ledger](https://www.ledger.com/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [Melis](https://www.melis.io/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [Neutrino Wallet](https://neutrino.cash/) | | | | ✔ | 2023, 2025, 2026 |
| [Opal Wallet](https://opalwallet.cash) | | | | ✔ | 2025, 2026 |
| [OPTN](https://www.optnlabs.com/) | | | | ✔ | 2026 |
| [Paytaca](https://www.paytaca.com/) | ✔ | | | | 2023, 2024, 2025, 2026 |
| [PurelyPeer](https://purelypeer.cash/) | ✔ | | | | 2026 |
| [Satochip](https://satochip.io/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [Selene Wallet](https://selene.cash/) | ✔ | | | | 2024, 2025, 2026 |
| [Stack Wallet](https://stackwallet.com/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [Trezor](https://trezor.io/) | | | | ✖ | 2023, 2024, 2025, 2026 |
| [Trust Wallet](https://trustwallet.com/) | | | | ✔ | 2023, 2025, 2026 |
| [XO.cash](https://xo.cash/) | ✔ | | | | 2025, 2026 |

### Projects & Industry

Responses from exchanges, services, developer tooling, and other projects and businesses that support Bitcoin Cash.

| Stakeholder | Approve | Disapprove | Neutral | Asked / no response | Previously asked |
| --- | :---: | :---: | :---: | :---: | --- |
| [1KBCH](https://1kbch.com/) | ✔ | | | | 2026 |
| [3xpl](https://3xpl.com/) | | | | ✔ | 2024, 2025, 2026 |
| [58 Opals](https://58opals.com) | | | | ✔ | 2025, 2026 |
| [A Fifth of Gaming](https://afifthofgaming.com/) | ✔ | | | | 2025, 2026 |
| [ActorForth](https://github.com/ActorForth/ActorForth) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [All IN APE](https://ph.all-in-ape.com/shop/) | ✔ | | | | 2026 |
| [Allodium](https://allodium.is/) | ✔ | | | | 2023, 2024 |
| [Amagi Finance](https://amagi.finance/) | | | | ✔ | 2025, 2026 |
| [Antpool](https://www.antpool.com/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [AnyHedge](https://anyhedge.com/) | ✔ | | | | 2023, 2024, 2025, 2026 |
| [Aptissio](https://www.aptissio.com/) | ✔ | | | | 2024, 2025, 2026 |
| [awesomebitcoin.cash](https://awesomebitcoin.cash/) | ✔ | | | | 2023, 2024, 2025, 2026 |
| [badgers.cash](https://badgers.cash) | | | | ✔ | 2025, 2026 |
| [Ballet Global](https://www.ballet.com/) | | | | ✔ | 2025, 2026 |
| [BCH Blaze](https://x.com/bchblaze) | ✔ | | | | 2026 |
| [BCH Bliss](https://www.bliss.cash/) | ✔ | | | | 2025, 2026 |
| [BCH BULL](https://bchbull.com/) | ✔ | | | | 2023, 2024, 2025, 2026 |
| [BCH Bullet](https://thebchbullet.substack.com/) | ✔ | | | | 2026 |
| [BCH DevSuite](https://devsuite.actorforth.org/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [BCH Guru](https://bch.guru/) | ✔ | | | | 2024, 2025, 2026 |
| [BCH Latam](https://www.instagram.com/bchlatam/) | ✔ | | | | 2023, 2025, 2026 |
| [BCH PUMP](https://bchpump.cash/) | ✔ | | | | 2026 |
| [BCH-1](https://bch-1.org/) | ✔ | | | | 2026 |
| [BCH-Cockpit](https://github.com/hosseinzoda/bchcockpit) | ✔ | | | | 2026 |
| [bch-rpc-explorer](https://github.com/sickpig/bch-rpc-explorer) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [BCH.games](https://bch.games/) | | | | ✔ | 2023, 2025, 2026 |
| [bch.info](https://bch.info/) | | | ✔ | | 2023, 2024, 2025, 2026 |
| [BCHExplorer.info](https://bchexplorer.info/) | ✔ | | | | 2025, 2026 |
| [BCHNinja](https://bch.ninja/) | ✔ | | | | 2024, 2025, 2026 |
| [BCHWorks.com](https://bchworks.com/) | ✔ | | | | 2023, 2025, 2026 |
| [BCMR Generator](https://github.com/mr-zwets/bcmr-generator) | ✔ | | | | 2025, 2026 |
| [BCMR Indexer](https://github.com/paytaca/bcmr-indexer) | ✔ | | | | 2025, 2026 |
| [bestbchwallets.com](https://www.bestbchwallets.com/) | ✔ | | | | 2023, 2025, 2026 |
| [BiggestLab](https://biggestlab.io) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [Binance](https://www.binance.com/) | | | | ✔ | 2023, 2025, 2026 |
| [Bit.com](https://www.bit.com/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [Bitauth IDE](https://ide.bitauth.com) | ✔ | | | | 2023, 2024, 2025, 2026 |
| [Bitauth.com](https://bitauth.com) | ✔ | | | | 2023, 2024, 2025, 2026 |
| [BitCANN](https://github.com/BitCANN/bitcann-contracts) | ✔ | | | | 2026 |
| [Bitcart](https://bitcart.ai/) | ✔ | | | | 2023, 2024, 2025, 2026 |
| [Bitcash](https://github.com/pybitcash/bitcash) | ✔ | | | | 2023, 2024, 2025, 2026 |
| [BitCats Heroes Club](https://bitcatsheroes.club/) | ✔ | | | | 2025, 2026 |
| [Bitcoin Cash Arequipa Educational Portal](https://t.me/bcharequipa) | ✔ | | | | 2026 |
| [Bitcoin Cash Argentina](https://bitcoincashargentina.com/) | ✔ | | | | 2024, 2025, 2026 |
| [Bitcoin Cash City](https://bchcity.com/) | | | ✔ | | 2024, 2025, 2026 |
| [Bitcoin Cash Explorer](https://explorer.salemkode.com/) | ✔ | | | | 2025, 2026 |
| [Bitcoin Cash Podcast](https://bitcoincashpodcast.com/) | ✔ | | | | 2023, 2024, 2025, 2026 |
| [Bitcoin Cash Transaction Aquarium](https://aquarium.cash/) | | ✔ | | | |
| [Bitcoin Cash TV](https://bitcoincashtv.com/) | | | | ✔ | 2025, 2026 |
| [Bitcoin Jason](https://bitcoinjason.com/) | | | ✔ | | 2024 |
| [Bitcoin.com](https://bitcoin.com/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [BitcoinCash.org](https://bitcoincash.org/) | | | | ✔ | 2023, 2025, 2026 |
| [BitcoinCashClient](https://github.com/david-shattuck/BitcoinCashClient) | ✔ | | | | 2025, 2026 |
| [BitcoinCashPool](https://bitcoincashpool.org/) | | | | ✔ | |
| [BitcoinCashTokyo](https://forum.bitcoincash.tokyo/) | ✔ | | | | |
| [BitcoinCash GlobalLotto](https://bitcoincashgloballotto.com/) | ✔ | | | | 2026 |
| [BitcoinOutLoud](https://www.youtube.com/@BitcoinOutLoud) | | | | ✔ | 2025, 2026 |
| [BitcoinVN](https://bitcoinvn.io/) | ✔ | | | | 2023, 2025, 2026 |
| [Bitfinex](https://www.bitfinex.com/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [BitFlyer](https://bitflyer.com/) | | | | ✔ | 2023, 2025, 2026 |
| [Bitgree](https://www.bitgree.com/) | ✔ | | | | 2025, 2026 |
| [Bithumb](https://www.bithumb.com/) | | | | ✖ | 2023, 2024, 2025, 2026 |
| [Bitjson.com](https://bitjson.com/) | ✔ | | | | 2025, 2026 |
| [BitPay](https://bitpay.com/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [Bitspay](https://www.bitspay.io/) | | | | ✔ | 2023 |
| [Bitstamp](https://www.bitstamp.net/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [Blockchair](https://blockchair.com/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [BlockExplorer.cash](https://blockexplorer.cash/) | | ✔ | | | |
| [Blockonomics](https://www.blockonomics.co/) | | | | ✔ | 2023, 2025, 2026 |
| [Bmap.app](https://bmap.app/) | | ✔ | | | 2023, 2024, 2025, 2026 |
| [Buy Hodl Sell](https://buyhodlsell.com/) | ✔ | | | | 2023, 2025, 2026 |
| [Cash-Ninjas](https://ninjas.cash/) | | | | ✔ | 2024, 2025, 2026 |
| [CashAccounts](https://gitlab.com/cash-accounts) | ✔ | | | | 2023, 2024, 2025, 2026 |
| [CashChannels.org](http://cashchannels.org/) | ✔ | | | | 2023, 2024, 2025, 2026 |
| [cashflow.dev](https://cashflow.dev/) | | ✔ | | | 2026 |
| [CashFusion Red Team](https://fusionstats.redteam.cash/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [CashFusion.org](https://cashfusion.org/) | | | | ✔ | 2023, 2025, 2026 |
| [CashID.info](https://www.cashid.info/) | ✔ | | | | 2023, 2024 |
| [cashlab](https://github.com/hosseinzoda/cashlab) | ✔ | | | | 2026 |
| [cashp](https://github.com/Ekliptor/cashp) | | | | ✔ | 2025, 2026 |
| [CashScript](https://cashscript.org/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [CashScript-Py](https://pypi.org/project/cashscript-py/) | ✔ | | | | 2026 |
| [CashTags](https://tags.infra.cash/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [CashTokens Airdrop Tool](https://github.com/mr-zwets/airdrop-tool) | ✔ | | | | 2025, 2026 |
| [CashTokens Studio](https://cashtokens.studio/) | ✔ | | | | 2025, 2026 |
| [CashTokens.org](https://cashtokens.org/) | ✔ | | | | 2024, 2025, 2026 |
| CasualBCH Podcast | | | | ✔ | 2025, 2026 |
| [CatDex](https://vox.cash/cat) | ✔ | | | | 2026 |
| [Cauldron](https://www.cauldron.quest/) | ✔ | | | | 2024, 2025, 2026 |
| [Chaingraph](https://chaingraph.cash/) | ✔ | | | | 2023, 2024, 2025, 2026 |
| [Code Valley (Emergent Coding)](https://codevalley.com) | | | ✔ | | 2024, 2025, 2026 |
| [Coinbase](https://www.coinbase.com/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [Coinbooth](https://coinbooth.io/) | | ✔ | | | 2023, 2025, 2026 |
| [Coincheck](https://coincheck.com/) | | | | ✔ | 2023, 2025, 2026 |
| [CoinSpectrum](https://coin-spectrum.com/) | | ✔ | | | |
| [Crypto.com](https://crypto.com/) | | | | ✔ | 2023, 2025, 2026 |
| [CryptoKnights.games](https://cryptoknights.games) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [Developers.Cash](https://developers.cash/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [Documentation.cash](https://documentation.cash/) | ✔ | | | | 2023, 2024, 2025, 2026 |
| [dropship.cash](https://dropship.cash) | ✔ | | | | 2026 |
| [Electrum-Cash NPM libraries](https://electrum-cash.gitlab.io/application/) | ✔ | | | | 2026 |
| [F2Pool](https://www.f2pool.com/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [Flipstarter.cash](https://flipstarter.cash/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [Flowee Products](https://flowee.org/products/) | | ✔ | | | 2023, 2024, 2025, 2026 |
| [Forward Financial](https://forwardfi.com/) | ✔ | | | | 2025, 2026 |
| [Foundry](https://foundrydigital.com/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [Fountainhead Cash](https://fountainhead.cash/) | | | | ✖ | 2023, 2024, 2025, 2026 |
| [Fulcrum](https://github.com/cculianu/Fulcrum) | | | ✔ | | 2023, 2024, 2025, 2026 |
| [FundMe.cash](https://fundme.cash) | | | | ✔ | 2025, 2026 |
| [Future Bitcoin Cash](https://futurebitcoin.cash) | ✔ | | | | 2025, 2026 |
| [Gemini](https://www.gemini.com/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [General Protocols](https://generalprotocols.com) | ✔ | | | | 2023, 2024, 2025, 2026 |
| [George Donnelly](https://georgedonnelly.com/) | ✔ | | | | 2023, 2025, 2026 |
| [Googol.cash Testnet Faucet](https://tbch.googol.cash/) | ✔ | | | | 2023, 2024, 2025, 2026 |
| [GoUrl.io](https://gourl.io/) | | | | ✔ | 2023, 2025, 2026 |
| [Guanaco.fi](https://www.guanaco.fi/) | ✔ | | | | 2026 |
| [HelpMe.Cash](https://helpme.cash/) | | | | ✔ | 2023, 2025, 2026 |
| [HTX](https://www.htx.com/) | | | | ✔ | 2025, 2026 |
| [Hur project](https://hur-project.gitlab.io/hur-freelancers/) | ✔ | | | | 2025, 2026 |
| [IPFS-BCH](https://ipfs-bch.pat.mn/) | ✔ | | | | 2025, 2026 |
| [Johoe's Mempool Statistics](https://jochen-hoenicke.de/queue/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [Kallisti.cash](https://kallisti.cash/) | ✔ | | | | 2025, 2026 |
| [Knuth Libraries](https://github.com/k-nuth) | ✔ | | | | 2023, 2024, 2025, 2026 |
| [Konk](https://konk.market/) | ✔ | | | | 2026 |
| [Kraken](https://kraken.com/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [KuCoin](https://www.kucoin.com/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [Life Labs HTMA](https://lifelabshtma.com/) | | | | ✔ | 2025, 2026 |
| [Living Room of Satoshi](https://www.livingroomofsatoshi.com/) | | | | ✔ | 2023, 2025, 2026 |
| [Mainnet.cash](https://mainnet.cash/) | ✔ | | | | 2023, 2024, 2025, 2026 |
| [Maxbit Digital Asset](https://www.maxbit.com/) | ✔ | | | | 2026 |
| [Maxme](https://www.maxme.co.th/) | ✔ | | | | 2026 |
| [Melroy's BCH Explorer](https://explorer.melroy.org) | | | ✔ | | 2024, 2025, 2026 |
| [Memo Technology, Inc.](https://memo.cash/) | | ✔ | | | 2023, 2024, 2025, 2026 |
| [MEXC](https://www.mexc.com/) | | | | ✔ | 2023, 2025, 2026 |
| [Mining-Dutch](https://www.mining-dutch.nl/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [minisatoshi.cash](https://minisatoshi.cash/) | ✔ | | | | 2025, 2026 |
| [Moria Protocol](https://www.moria.money/) | ✔ | | | | 2025, 2026 |
| [NanoGPT](https://nano-gpt.com/) | ✔ | | | | 2026 |
| [Ndax](https://ndax.io/) | | | | ✔ | 2025, 2026 |
| [NeonDaThal](https://www.youtube.com/@NeonDaThal/) | ✔ | | | | 2025, 2026 |
| [NOWPayments](https://nowpayments.io/) | | | | ✔ | 2023, 2025, 2026 |
| [OKX](https://www.okx.com/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [One.Surgery](https://one.surgery/) | | | | ✔ | 2023, 2025, 2026 |
| [Opal Base](https://github.com/58opals/OpalBase) | | | | ✔ | 2025, 2026 |
| [OpenCashDAO](https://github.com/OpenCashDAO/opencashdao-contracts) | ✔ | | | | 2026 |
| [OpenTokenRegistry](https://otr.cash/) | ✔ | | | | 2024, 2025, 2026 |
| [Oracles.cash](https://oracles.cash/) | ✔ | | | | 2023, 2024, 2025, 2026 |
| [Panmoni](https://panmoni.com/) | ✔ | | | | 2023, 2025, 2026 |
| [ParyonUSD](https://paryonusd.com/) | ✔ | | | | 2025, 2026 |
| [Paytaca POS](https://github.com/paytaca/paytaca-pos) | ✔ | | | | 2025, 2026 |
| [Pepi](https://pepi.cash/) | ✔ | | | | 2025, 2026 |
| [Permissionless Software Foundation](https://psfoundation.cash/) | | | ✔ | | 2023, 2024, 2025, 2026 |
| [photons](https://vox.cash/energy) | ✔ | | | | 2026 |
| [Poolin](https://www.poolin.com/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [Pos.cash](https://github.com/softwareverde/pos-cash) | | | | ✔ | 2023, 2025, 2026 |
| [Prompt.cash](https://prompt.cash/) | ✔ | | | | 2023, 2025, 2026 |
| [python-bitcoincash](https://github.com/dagurval/python-bitcoincash) | ✔ | | | | 2023, 2024, 2025, 2026 |
| [rbch](https://github.com/Rucknium/rbch) | | | | ✔ | 2023, 2025, 2026 |
| [Read.cash](https://read.cash/) | ✔ | | | | 2023, 2024, 2025, 2026 |
| [Real Bitcoin Cash](https://realbitcoin.cash/) | ✔ | | | | 2026 |
| [Revoke](https://revoke.cash/) | | | | ✔ | 2023 |
| [Riften Labs](https://www.riftenlabs.com/) | ✔ | | | | 2025, 2026 |
| [Rostrum](https://gitlab.com/bitcoinunlimited/rostrum) | ✔ | | | | 2023, 2024, 2025, 2026 |
| [rust-bitcoincash](https://gitlab.com/rust-bitcoincash/rust-bitcoincash/) | ✔ | | | | 2023, 2024, 2025, 2026 |
| [SAFAs](https://vox.cash/) | ✔ | | | | 2026 |
| [SatoshiDice](https://satoshidice.com/) | | | | ✔ | 2023, 2025, 2026 |
| [ScanToPay.cash](https://scantopay.cash/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [ShapeShift](https://shapeshift.com/) | | | | ✖ | 2023, 2025, 2026 |
| [Shinobi Art Engine](https://github.com/cashninjas/shinobi-art-engine) | | | | ✔ | 2025, 2026 |
| [SideShift.ai](https://sideshift.ai/) | | | | ✔ | 2023, 2024, 2025, 2026 |
| [SimpleSwap](https://simpleswap.io/) | | | | ✔ | 2023, 2025, 2026 |
| [SolidCash](https://solidcash.org/) | ✔ | | | | |
| [SolidSwap](https://solidswap.cash) | ✔ | | | | |
| [Stamps.Cash](https://stamps.cash/) | ✔ | | | | 2025, 2026 |
| [SwiftFulcrum](https://github.com/58opals/SwiftFulcrum) | | | | ✔ | 2025, 2026 |
| [Taiwan Bitcoin Cash (台灣比特幣現金)](https://twbitcoin.cash/) | ✔ | | | | 2025, 2026 |
| [TapSwap](https://tapswap.cash) | ✔ | | | | 2025, 2026 |
| [The Real Bitcoin Club](https://therealbitcoin.club/) | | ✔ | | | 2023, 2024, 2025, 2026 |
| [The Reapers](https://reapers.cash/) | | | | ✔ | 2025, 2026 |
| [THORSwap](https://thorswap.finance/) | | | | ✔ | 2023, 2025, 2026 |
| [Tipb.ch](https://tipb.ch) | | | | ✔ | 2025, 2026 |
| [Tokenaut](https://www.tokenaut.cash/) | ✔ | | | | 2025, 2026 |
| [TokenStork](https://tokenstork.com/) | ✔ | | | | 2025, 2026 |
| [Toomim Bros Bitcoin Mining Concern Ltd.](https://toom.im/) | | | | ✔ | 2024 |
| [True Node](https://truenode.xyz/) | ✔ | | | | 2026 |
| [Unspent Phi](https://unspent.app/) | ✔ | | | | 2024, 2025, 2026 |
| [Unspent.cash](https://unspent.cash/) | ✔ | | | | 2025, 2026 |
| [Upbit](https://www.upbit.com) | | | | ✔ | 2024, 2025, 2026 |
| [vegabch](https://github.com/hosseinzoda/vegabch) | ✔ | | | | 2026 |
| [ViaBTC](https://www.viabtc.com/) | ✔ | | | | 2023, 2024, 2025, 2026 |
| [Visionati](https://visionati.com/) | | | | ✔ | 2023, 2025, 2026 |
| [Vox.cash](https://vox.cash/) | ✔ | | | | 2026 |
| [Watchtower](https://watchtower.cash/) | ✔ | | | | 2023, 2024, 2025, 2026 |
| [whatisbitcoin.cash](https://whatisbitcoin.cash) | ✔ | | | | 2026 |
| [WhiteBIT](https://whitebit.com/) | | | | ✔ | 2023, 2025, 2026 |
| [XULU.TECH](https://xulu.tech/) | ✔ | | | | 2025, 2026 |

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

>>I am ok with this upgrade. In fact if for some random reason we *don’t* do it, it still might be useful to merge the tick abstraction *anyway* now in order to keep the options open.
>
>Based on this statement from @cculianu , I APPROVE of the Fab(u)lous! CHIP.
>
>We’re very grateful to Calin for the challenging task he took on implementing this. As well as monumental task @bitcoincashautist has undertaken to sort this all out. The *Tick* abstraction will certainly pay dividends in perpetuity! BRAVO!
>
>Below is a list of all the time contracts I know about and the mechanisms, we’ll want to check these on Chipnet before May.
>
>|Contract|From|Code|Variant|Haz Chipnet|
>| --- | --- | --- | --- | --- |
>|[Last Will Plugin](https://github.com/KarolTrzeszczkowski/Electron-Cash-Last-Will-Plugin/blob/master/last-will-plugin/last_will_contract.py)|Feb 2019|Sequence|seconds|?|
>|[ Mecenas Plugin](https://github.com/KarolTrzeszczkowski/Mecenas-recurring-payment-EC-plugin)|Aug 2019|Sequence|seconds|?|
>|[AnyHedge](https://gitlab.com/GeneralProtocols/anyhedge/contracts/-/blob/development/contracts/v0.9/bytecode.asm)|Oct 2020|Locktime|height|?|
>|[Hodl](https://github.com/mainnet-pat/hodl_ec_plugin)|Jun 2021|Locktime|height|?|
>|[Unspent Perpetuity](https://github.com/2qx/bitcoin-cash-forever)|June 2022|Sequence|height|:ballot_box_with_check:|
>|[Unspent Faucet](https://github.com/2qx/unspent/tree/main/packages/phi/src/contract/faucet/cash)|June 2022|Sequence|height|:ballot_box_with_check:|
>|[Unspent Annuity](https://github.com/2qx/unspent/tree/main/packages/phi/src/contract/annuity/cash)|Nov 2022|Sequence|height|:ballot_box_with_check:|
>|[EmeraldDao](https://gitlab.com/0353F40E/emerald-dao/-/tree/main/contracts/v2-1-0)|May 2023|Locktime|?|?|
>|[BadgerStake](https://github.com/SayoshiNakamario/BadgersStake/blob/main/BadgerStake.cash)|May 2024|Sequence|height|:ballot_box_with_check:|
>|[FBCH](https://futurebitcoin.cash/)|Aug 2024|Locktime|height|:ballot_box_with_check:|
>|[drip-mine](https://gitlab.com/0353F40E/drip-mine)|Jan 2025|Sequence|height|:ballot_box_with_check:|
>|[Moria](https://gitlab.com/riftenlabs/moria/moria-contract)|May 2025|?|?|:ballot_box_with_check:|
>|[AxeSwap](https://github.com/mainnet-pat/axeswap/tree/master)|April 2025|Sequence|either|?|
>|[SmallDb](https://github.com/2qx/vox/blob/main/packages/small/src/template.v3.json)|July 2025|Sequence|height|:ballot_box_with_check:|
>|[Vox](https://github.com/2qx/vox/blob/main/packages/future/src/template.v2.json)|Nov 2025|CLV & CSV|height & height|:ballot_box_with_check:|
>|[FlowGuard](https://github.com/winsznx/flow-guard/)|Mar 2026|Locktime|seconds|?|
>|[Payron](https://github.com/ParyonUSD/contracts/blob/67e4b16e77aa14616bf3d5a574a1abf278f03817/contract_docs/contract_safety.md#locktime-enforcement)|April 2026|Introspection|height|?|
>|[Photon](https://github.com/2qx/vox/blob/main/packages/photon/src/template.v3.2.json)|Aug 2026|Sequence|height|:ballot_box_with_check:|
>|[SAFA](https://bitcoincashresearch.org/t/safas-a-sha256-asic-minable-automated-token-market/2123)|TBD 2026|Sequence|height|-|
>
>Gitlab appears to be rate limiting me so I wasn’t able to fill in all the blanks, but may do that later.
>
>## Note on the looming rebranding
>
>This is an effort that BCA proposed in March 2025, and has no doubt been thinking on for years. It it goes forward with broad consensus, it will be something we all contributed toward and approved of.
>
>But if all that work gets retroactively rebranded next week in a way that is in poor taste, it’s a bit of a rug for the folks who thought they were working on a project with broad mass appeal.
>
>I realize forums, microphones, conferences and loyalty are not free, and the folks who sponsor things can have a lot of sway as to how things are marketed. But I strongly disapprove of taking something people invested a tremendous amount of effort in, and retroactively rebranding it in a toxic infantile way.

<p align="right">&mdash;
<a href="https://github.com/2qx">2qx</a>,
<a href="https://vox.cash/">vox.cash</a>,
<a href="https://unspent.cash/">unspent.cash</a>,
<a href="https://futurebitcoin.cash/">futurebitcoin.cash</a>,
<a href="https://awesomebitcoin.cash/">awesomebitcoin.cash</a>,
<a href="https://vox.cash/cat">CatDex</a>,
<a href="https://vox.cash/energy">photons</a>,
SAFAs, etc.
<a href=https://bitcoincashresearch.org/t/2095/172">(source)</a>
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

Follow-up:

>I've been running a tempnet lab to gather live data on the upcoming BCH Faster Blocks upgrade before deployment.
>
>tempnet.bch.ninja
>
>You can broadcast a random transaction on tempnet and chipnet and watch your transaction get mined in real time.
>
>We're also measuring how ABLA and DAA respond as well as time-to-first-confirmation in terms of both blocks and wallclock time.
>
>Running this lab has effectively squashed any remaining unease I had about the upgrade! Check it out - suggestions welcome.
>
>5 more days until lock-in!

<p align="right">&mdash;
<a href="https://x.com/kzkallisti">kzKallisti</a>,
<a href="https://Kallisti.cash">Kallisti.cash</a>,
<a href="https://kallisti.io">kallisti.io</a>,
<a href="https://selene.cash">Selene Wallet</a>,
Selene Technology LLC,
<a href="https://xulu.tech">XULU.TECH LLC</a>,
<a href="https://bch.ninja">BCH Ninja</a>.
<a href="https://bitcoincashresearch.org/t/2095/33">(source 1)</a>
<a href="https://x.com/kzKallisti/status/2120263064217936297">(source 2)</a>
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

---

>I’m updating my statement from disapprove to cautiously APPROVE. In general I believe we can’t rest and need to continually move forward with the Bitcoin Cash consensus design (hopefully allowing the design to gradually converge). Each step forward has to be deliberate and we can’t afford costly mistakes. It is like walking a tightrope: one can’t stand still for long but also can’t make a misstep.
>
>I have great respect for Calin’s work and technical judgment and appreciate that he is open about his reservations about some aspects of the design (https://x.com/cculianu/status/2118422295077441864). It is not ideal to see these concerns before lock-in. At the same time, Calin seems sufficiently comfortable to move forward with the CHIP. The change is reversible and can be tweaked down the road. If necessary, some of the concerns Calin brought up in the post (10x header increase and a 10x difficulty reduction (before aligning the miner-only validation rules)) could be addressed with a more conservative drop to say 2.5 min blocks.
>
>I think the fast advancements in SI and quantum exert a pull on the block time downwards (a desire for increased margin for the lead up to “q-day”) and increase the urgency to move forward on this. At least until alternative algorithms can be efficiently expressed on the VM and are rolled out.
>
>As mentioned before, I believe reductions in block time increase the rigidity of the Bitcoin Cash system which in turn lowers its resilience to network storms. Something worth keeping in mind going forward.
>
>On the benefits to the user experience: I have no doubt end users will be happy with this change (though there is also a risk for some breakage in the wider ecosystem).
>
>Great respect to bitcoincashautist for authoring the CHIP and driving it forward!
>
>My previous statement:
>
>https://bitcoincashresearch.org/t/chip-2025-03-faster-blocks-gathering-statements-of-support-and-dissent/2095/99?u=albadsl

<p align="right">&mdash;
<a href="https://bitcoincashresearch.org/u/albaDsl">albaDsl</a>,
<a href="https://github.com/albaDsl/alba-dsl">AlbaDsl & AlbaVm</a> -- Experimental Haskell based tooling for Bitcoin Cash (BCH) contract development and testing.
<a href="https://bitcoincashresearch.org/t/2095/167">(source)</a>
</p>

---

>I have been concerned that changing the 10 minute schedule is distorting the coin too much from its fundamental design.  Not because Satoshi established the schedule, but because “10 minute blocks” often tops the bullet-point features of Bitcoin, so it will be an obvious major change if we go to 1 minute blocks.
>
>Bitcoin Cash should have been crowned the BTC ticker at the split and I have always wanted us to be in the best position to contend the throne.  But, now that BTC’s reputation is declining; as out-of-date, slow and expensive, with increasing involvement with the dinosaur financial establishment; I am now more motivated to distance ourselves from them.  The 10-minute block time itself is easily understandable as one of these old, out-of-touch policies that results in the coin being unwieldy.  So let’s break away from it.
>
>Although I approve the objective and the overall approach of the CHIP, I haven’t gone through the proposed implementations in detail, and would only be in favour of deployment if/when several experts have decided that these are solid.  However, take my vote as: “I would like this to proceed and succeed”!  Huge thanks to everyone who has put in such incredible amounts of work on this CHIP.
>
>– Andrew#128, CashScript-Py maintainer, BCHN contributor, Electron Cash contributor

<p align="right">&mdash;
Andrew#128,
<a href="https://pypi.org/project/cashscript-py/">CashScript-Py</a> maintainer,
BCHN contributor, Electron Cash contributor.
(source: private message, 2026-11-10)
</p>

---

>Firstly, I approve and endorse the CHIP proposed by bitcoincashautist for 1 minute blocks for BCH.
>
>I've left it late with my statement because I was genuinely undecided and at times was against the idea. My belief was and to a certain extent still is that we haven't moved the needle enough on adoption with focus on finding the right products to market to the right people consistently that 0-conf would be accepted as the safe low-value payment solution that it is. I felt that bending ourselves to fit a market that is largely indifferent to our cause and in many cases hostile to it rather than focusing harder on using our superior toolset to reach those that need it, would be kicking the adoption can down the road. But with time, i realised that this is as an ideological standpoint rather than a logical one. It was also focusing solely on my preferred use case. The reality is that the world is full of markets with different use cases for money and to reject them as not worthy of using your money is cutting off your nose to spite your face. BCH needs to be for everyone, regardless of use case and compete with the other projects for market share. Focusing on a technical area such as a change to 1 min blocks doesn't mean we can't also up the ante with regards to chasing mass adoption by providing products that people need and where appropriate, using 0-conf. That's on all of us to do that, not blame it on mindshare or anything else.
>So next, I understood the positives but I had my concerns about the potential negatives for right now but also for the long term where we need to be sure we can mitigate any threats that we cant foresee right now. bitcoincashautist has very diligently researched this CHIP and demonstrated every possible scenario to death. He's such a massive asset to the community and one of the reasons I felt confident in switching my endorsement to approve. I greatly appreciate the work he has put into this CHIP and fully back the switch to 1-minute blocks.
>Kallisti's demonstration of 1-min blocks on tempnet recently also helped to persuade me of the merits of blocks coming in much quicker across the board.
>This has been a CHIP that has had stakeholders more undecided and been debated more than previous years but I believe that as a result, this will prove to be a solid upgrade and keep us moving forward and innovating into what will prove to be the most temultuous years coming up.
>Proud to fighting alongside you. Proud to be a bcasher. 💚

<p align="right">&mdash;
<a href="https://x.com/NeonDaThal">Neon(Da)Thal</a>,
<a href="https://bitcoincashgloballotto.com/">BitcoinCash GlobalLotto</a>,
<a href="https://konk.market/">Konk</a>.
([source](https://x.com/NeonDaThal/status/2121022510061731921))
</p>

---

>I support CHIP-2025-03 Faster Blocks for Bitcoin Cash because it works to satisfy the market demand for timely block confirmation with minimal impacts to other important blockchain properties.

<p align="right">&mdash;
Paul Chandler,
<a href="https://aptissio.com/">Aptissio Australia Pty Ltd</a>.
(source: private message, 2026-11-13)
</p>

---

>I on behalf of myself, BitCANN and OpenCashDAO support CHIP-2025-03 Faster Blocks for the upcoming May 2027 Bitcoin Cash upgrade!
>
>I really appreciate all the work that has gone into making this possible. It's exciting to see this kind of progress in the BCH ecosystem!
>
>I also hope a future upgrade addresses the limitations of nLockTime and nSequence, either through a new transaction format or some clever mechanism, allowing contract developers to fully benefit from faster block times through more precise and flexible time-based conditions.

<p align="right">&mdash;
<a href="https://github.com/kiok46">kiok46</a>.
<a href="https://github.com/BitCANN/bitcann-contracts">BitCANN</a>,
<a href="https://github.com/OpenCashDAO/opencashdao-contracts">OpenCashDAO</a>.
(source: private message, 2026-11-13)
</p>

---

>I’ve had Cauldron swaps fail multiple times due to contention in the same pool from other users, and then having to wait it out for the next block confirmation, so I’m looking forward to this being less of an issue.
>
>I shared the concerns outlined in the “Not Yet” essay but with recent increased effort from the superb engineers across the community, it looks to be now achievable safely.
>
>The Bitcoin Cash Tokyo meetup and community hereby announces support for Bitcoin Cash CHIP-2025-03 and 1-minute blocks.
>
>Go BCH!

<p align="right">&mdash;
<a href="https://forum.bitcoincash.tokyo/u/bigV">bigV</a>.
<a href="https://forum.bitcoincash.tokyo/">BitcoinCashTokyo</a>.
([source](https://forum.bitcoincash.tokyo/d/292-one-minute-blocks/4))
</p>

---

>I recommend activation of CHIP-2025-03 Faster Blocks for Bitcoin Cash in the May 2027 Upgrade. I'm confident in the extensive cross-implementation testing and verification performed for this CHIP, and I consider it a major advance for BCH’s competitiveness, censorship resistance, and network security.

<p align="right">&mdash;
<a href="https://x.com/bitjson">Jason Dreyzehner</a>,
<a href="https://ide.bitauth.com/">Bitauth IDE</a>,
<a href="https://chaingraph.cash/">Chaingraph</a>,
<a href="https://libauth.org/">Libauth</a>.
<a href="https://x.com/bitjson/status/2121342210201321658">(source)</a>
</p>

---

>BCHN maintainers’ commitment to CHIP-2025-03 Faster Blocks for Bitcoin Cash
>
>The Bitcoin Cash Node maintainers hereby commits to implementing CHIP-2025-03 Faster Blocks for Bitcoin Cash in the next node release, for mainnet activation on May 15th, 2027.
>
>This upgrade has seen the most controversy among the Bitcoin Cash community since 2021, it has not been easy for us to call it given the lively discussions that are still ongoing. This change affects a much wider number of services and users, unlike many of our past upgrades.
>
>In contrast to other prominent upgrades like Cashtokens, various Script upgrades and ABLA, this is not an “operators must take a few minutes to upgrade, everyone else can sit tight, people who want it can then enjoy it” upgrade. From exchanges to explorers to wallets, a significant part of the ecosystem operates on assumptions of a 10-minute blocktime, so upgrade costs are higher than anything we have done so far.
>
>The benefits claimed are significant, but controversial: There has been no lack of skepticism towards its utility, some of them from well-known and well-respected community members and developers. As the plumbers at the base layer, we understand these concerns.
>
>On the other hand, it is important to understand valid arguments for the proposal. A shorter blocktime has simmered in BCH’s background all the way since 2018, so this is not a brand new proposal that came out of nowhere last year. While the reduced latency to first confirmation is of questionable use through BCH’s past, increasingly sophisticated BCH-native smart contract usecases and startups changed that in recent years.
>
>The CHIP has exhaustively listed comparisons of its pros and cons, and we urge as many members of the community to read them if you have not already. It is one of the longest CHIPs we have seen, and has achieved excellent coverage given what’s practically possible.
>
>At the end of the day, we do have to take a stand. It is our assessment that BCH is ready to activate this CHIP in May 2027.
>
>Let’s do this.
>
>For those with concerns over safety, our technical work has now matured to the point where we are reasonably sure of its stability. The fact remains that we are in extraordinarily turbulent times in terms of software safety, so we’ll urge interested parties to proactively take part in testing on Chipnet these coming months, more than any upgrade we have experienced so far.
>
>Common Chipnet nodes are expiring in a few days. While a proper release will come later just as they did in the past years, we have a preview release on the same consensus rules, whose source code is at
>
>https://gitlab.com/cculianu/bitcoin-cash-node/-/commits/blocktime/wip_preview
>
>and binaries only for Chipnet can be downloaded at
>
>https://download.bitcoincashnode.org/misc/builds/upgrade2027_temp/
>
>We urge all Chipnet operators and miners to upgrade your nodes ASAP. For mainnet and rest of the testnets, please sit tight and wait for a proper release a few weeks from now.
>
>Sincerely,
>
>The Bitcoin Cash Node team.

<p align="right">&mdash;
<a href="https://bitcoincashnode.org/">Bitcoin Cash Node (BCHN)</a>.
<a href="https://bitcoincashnode.org/en/newsroom/2026-11-14_opinion_on_faster_blocktime">(source)</a>
</p>

---

>BuyHodlSell supports the Faster Blocks CHIP for Bitcoin Cash’s May 2027 upgrade.
>
>We see a 1-minute block target as a step toward more innovation, new use cases, and better user experiences—preparing BCH for the needs of the modern world.

<p align="right">&mdash;
<a href="https://buyhodlsell.com">BuyHodlSell</a>.
<a href="https://x.com/buyhodlsell/status/2121591983223566388">(source)</a>
</p>

---

>The idea of 1 minute blocks is definitely a good one and is the way forward for BCH
>As a user, I am happy to wait less on confirmations in payment processors and exchanges
>As Bitcart developer, we're ready in any case as we depend on Electron Cash

<p align="right">&mdash;
<a href="https://bitcart.ai/">Bitcart</a>.
(source: private message, 2026-11-14)
</p>

---

>We at Guru Labs are excited about the work to upgrade Bitcoin Cash to a 1-minute block interval!
>For our smart contract apps this means fewer chained transactions spending a long time in the mempool, where the whole transaction chain might be undone by a competing transaction.
>We expect this change to really improve the user experience of BCH generally and mostly solve the problem of variance in block time, where outlier blocks could take over half an hour for a first-block confirmation.
>
>The community reception, review and initial statements have been very reassuring.
>We look forward to seeing 1-minute blocks activate on mainnet in May 2027!

<p align="right">&mdash;
<a href="https://bch.guru/">BCHGuru-dev</a>.
(source: private message, 2026-11-14)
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

---

>I am Australia’s greatest Bitcoin Cash advocate, lobbyist for Bitcoin Cash as Australian legal tender, founder, custodian, and defender of Bitcoin Cash City, creator of Code Valley software components market, and currently responsible for greater than 22% of all Bitcoin Cash blockchain economic activity world-wide.
>
>My position on the **CHIP-2025-03 Faster Blocks for Bitcoin Cash** is **Neutral** for the following reasons:
>
>1. **Impact** : Moving to 1m blocks will not impact me, my businesses, technology partners, merchants of the Bitcoin Cash City, or any users I know of. I will be surprised if any merchant will notice any change should the CHIP go ahead. The killer app for Bitcoin Cash is CASH and our superpower is 0-conf. Moving to one minute blocks will not change the extraordinary speed and utility of 0-conf in any way. I disagree that 1minute blocks will reduce 0-conf risk as the bulk of the 0-conf risk occurs in the first second after the transaction is broadcast. Merchants already have excellent tools to detect DS fraud (even without DS proofs), make an arrest etc., regardless of which transaction is eventually confirmed.
>2. **Nostalgia** : While 10min blocks is mentioned in the Bitcoin whitepaper, I note it is only by way of an example in **Se** **ction 7 – Reclaiming Disk Space** . However 10min blocks was selected by Satoshi and embodied in the first node implementation and I consider this parameter a tangible link to Bitcoin Cash’s roots as the real Bitcoin and legitimate custodian of the Bitcoin mission. After the hijacking, Bitcoin Cash took the high moral ground of restoring the original cash properties of Bitcoin. It might only be me, but I would love to maintain this link with Bitcoin for the day when Bitcoin Cash is again called Bitcoin.
>3. **Resources** : Moving to 1 minute blocks effectively increases the block header size 10 fold compared to its transaction content. While this is hardly a showstopper for me, and would of course be barely noticeable when that happy day arrives whereupon Bitcoin Cash has overtaken the world’s credit card processors and is fielding ~2.2 GB blocks, we are advocates for on-chain scaling, and I feel we should be constantly improving our block efficiency at every step.
>
>While I personally respectfully disapprove of this CHIP, I register **Neutral** and hope others may realise an advantage outweighing weakening our link to the original Bitcoin. I respect the CHIP process and will do my utmost to support whichever outcome succeeds. I want to thank Calin Culianu and bchautist, and many others for the enormous effort put into this CHIP. It is an impressive body of work and another great example of the extraordinary performance of our unique governance model. Anyone taking a look at this, or any other CHIP, will be compelled to cite Bitcoin Cash as the leading candidate for global money. While not an obvious feature, our governance provides businesses and industry the quiet confidence to proceed with Bitcoin Cash plans, development, and adoption knowing the Bitcoin mission is in safe hands.

<p align="right">&mdash;
<a href="https://bitcoincashresearch.org/u/codevalley">Noel Lovisa</a>,
<a href="https://www.codevalley.com/">Code Valley Software Components Market, Emergent Coding</a>,
<a href="https://bchcity.com/">Bitcoin Cash City</a>.
<a href="https://bitcoincashresearch.org/t/2095/189">(source)</a>

Maintainer response: https://bitcoincashresearch.org/t/2095/190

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

---

>Disapprove for the one minute block proposal
>
>I want to acknowledge the large amount of work that has gone into this proposal, and understand the desires of many within this community to want to increase the block speed.
>
>First a tiny intro to who I am, as I do stay within the shadows. Most visibly, and least importantly, I’m running the [aquarium.cash ](http://aquarium.cash) transaction visualizer, and the [blockexplorer.cash ](http://blockexplorer.cash) block explorer for all Bitcoin Cash chains. I maintain full nodes for testnet3, testnet4, chipnet, tempnet and of course mainnet – with public fulcrum/electrum services on each. The BlockExplorer website isn’t built just to be a great explorer to use (although it is and will be improved more), it’s built as a proof of concept of my connector (.cash) libraries – what used to be called FloweeBridge, but it’s grown way beyond just Flowee. And BlockExplorer runs against a very custom version of Flowee the Hub called Rapids. What I think is amazing, is the speed of these binary APIs. And with a few additional generalized indexes on Rapids that Flowee doesn’t (yet?) have, I was able to build a block explorer that doesn’t even use any databases of its own and doesn’t have much BCH logic in it either. The entire chain abstracted by the connector library. And yet it can serve a whole lot of requests per second so I don’t even have to ban the webcrawlers – I just see them as a free stress test. What other blockexplorer do we have on BCH that is able to do that?
>
>It’s a lot of infrastructure, and it’s being built part-time beside a full-time job and a busy personal life. It’s built for a reason (and the reason isn’t to provide the explorer or the aquarium, they are just fun proof of concepts and test cases). I’m building something that I am genuinely excited for, and I’m keeping under wraps what that is other than that it already works as a proof of concept.
>
>So this is the lens through which I am viewing the 1-minute block proposal.
>
>Of course, 1-minute blocks are already working on Rapids, and through Connector, and on [BlockExplorer](https://bitcoincashresearch.org/t/tempnet-2027-chipnet-upgrade-pre-upgrade-testing/2173/15). So why do I still disapprove? For one, because it increases the full header sync by a factor of 10. Traffic, compute and storage all increases by an order of magnitude, so this impacts all SPV solutions. Although we can handwave away that factor 10 by calling it minimal in absolute terms of bytes, it does mean that BCH will need 10x as many servers to serve the same amount of SPV users in the future, and users will need 10x as much bandwidth and compute. (storage is solveable). It means that slow connections can no longer carry the headers, which is [the argument I made ](https://bitcoincashresearch.org/t/chip-2025-03-faster-blocks-for-bitcoin-cash/1513/149) about NFC devices synching their SPV-style wallet trustlessly when only connecting with a terminal very briefly.
>
>Nobody has produced such a payment system, and now likely no-one will. The point is mainly to look not only at what is seen, but also at what is unseen. The system that will never be built is a real cost, yet it will never be measured. I acknowledge that this argument cuts both ways – what will never be built on 10-minute blocks that would be built on 1-minute blocks would remain unseen if we never make the change.
>
>There’s also the ‘my plate is full’ argument. Even though much of my code will work fine with the one-minute blocks, I take Tom’s position seriously. It impacts me a whole lot more than many others in this space. Like many people, he spends his free time voluntarily producing amazing codebases others can use. If we lose Flowee (Hub and Pay) from the ecosystem, that is a massive loss. I have no desire to fill that void, even though the value of my infrastructure projects is impacted massively by Flowee leaving the scene. In the past, I’ve worked with Tom to bring Flowee the Hub the updates it needed, and it has been in sync with the network since last may’s upgrade. I’m however not going to ‘take over’ that project. I just don’t have the time or mindspace or patience and skills for that. Losing Flowee devalues all the work I have done over the past many years. Yes Rapids is based on Flowee, but it’s a fast-moving stream where I don’t care for backwards compatibility and don’t worry about how a change might impact someone else. It’s a selfish branch, deliberately so. Don’t expect it to replace Hub, it won’t.
>
>I don’t deny that it’s subjectively nice to see a block come in fast. I honestly enjoy that part of tempnet. It feels good. But what does it solve for me, and how does that compare to the costs to me? I’ve fallen in love with Bitcoin (and after the split BCH), and it always had a 10-minute block. That’s never been an issue, and it didn’t suddenly become one. There can be good and balanced reasons to turn BCH into something it wasn’t, but nothing fundamentally broke that needed fixing. BCH is doing perfectly what it was designed to do. The system didn’t break; the economic model didn’t break. The benefits and the costs are not equally distributed, I don’t consider myself getting the deal of a lifetime here.
>
>If the community moves ahead, I’ll accept that decision. I’ll do my part for my projects but won’t take on more because of it.

<p align="right">&mdash;
<a href="https://bitcoincashresearch.org/u/JohnGalt">John Galt</a>,
<a href="http://aquarium.cash/">aquarium.cash</a>,
<a href="http://blockexplorer.cash/">blockexplorer.cash</a>,
<a href="https://codeberg.org/JohnGalt/rapids/">rapids</a>.
<a href="https://bitcoincashresearch.org/t/2095/181">(source)</a>
</p>

Maintainer response: https://bitcoincashresearch.org/t/2095/182

---

>Memo never supports any CHIPs. Only changes BCH needs is to increase limits, like OP_RETURN size. On top of that, changing block time is a particularly bad idea.

<p align="right">&mdash;
<a href="https://memo.cash/">memo.cash</a>.
<a href="https://memo.cash/a/703b28fb7d">(source)</a>
</p>

---

>I support keeping 10-minute blocks as a deliberate design. TPS is not the issue. What breaks is the block-header chain. With 1-minute blocks it grows 10x faster, which hits SPV wallets: sync time, verification time, and 10x the storage for block headers. A mobile SPV wallet won’t notice at first, but as blocks accumulate its load time will keep increasing. In the long term, faster blocks have more trade-offs than advantages. If blocks take much longer than 10 minutes (e.g., 30), I would also propose adjusting difficulty faster to bring them back to target. I would prefer to keep the 10-minute chain as a reserve and not abandon it through a chain split, rather than migrating fully to a 1-minute chain.
>
>PS. Faster blocks also move away from the whitepaper design. Section 8 sizes the header chain at 10-minute blocks, about 4.2 MB per year, and Bitcoin Cash is the chain closest to the whitepaper spec today. Try any other fast-block chain (15 seconds, 1 minute) and compare it with Bitcoin Cash. In my experience 10-minute blocks work much better than fast blocks, unless you want the shiny confirmations of a third-party service. But that is a UI/UX improvement for that service, not a consensus change, and it puts much less stress on the blockchain infrastructure.
>
>[Why 10 minute blocks? ](https://coin-spectrum.com/blog/ten-minute-blocks)

<p align="right">&mdash;
<a href="https://coin-spectrum.com/">CoinSpectrum</a>.
<a href="https://bitcoincashresearch.org/t/2546/9">(source)</a>
</p>

Maintainer response: https://bitcoincashresearch.org/t/2546/11
