# Motivation & Benefits: Extended Analysis

Extended background, variance analysis, and detailed benefits supporting [CHIP-2025-03 Faster Blocks for Bitcoin Cash](./readme.md).

## Historical Context: Why 10 Minutes?

Bitcoin's 10-minute block time has been an ingrained and mostly unquestioned part of its design since inception.
In the Bitcoin whitepaper ([Section 7. Reclaiming Disk Space](https://github.com/ibz/bitcoin-whitepaper-markdown/blob/master/bitcoin-whitepaper.md#7-reclaiming-disk-space)), it was only mentioned once, when discussing node memory requirements:

>A block header with no transactions would be about 80 bytes. If we suppose blocks are generated every 10 minutes, 80 bytes * 6 * 24 * 365 = 4.2MB per year. With computer systems typically selling with 2GB of RAM as of 2008, and Moore's Law predicting current growth of 1.2GB per year, storage should not be a problem even if the block headers must be kept in memory.

When the paper was first revealed on the Cryptography Mailing List, it was also mentioned only once, alongside an explanation of Bitcoin's difficulty adjustment algorithm (DAA):

>> Further, your description of events implies restrictions
>> on timing and coin generation - that the entire network
>> generates coins slowly compared to the time required for
>> news of a new coin to flood the network
>
>Sorry if I didn't make that clear. The target time between blocks will probably be 10 minutes.
>
>Every block includes its creation time. If the time is off by more than 36 hours, other nodes won't work on it. If the timespan over the last 6*24*30 blocks is less than 15 days, blocks are being generated too fast and the proof-of-work difficulty doubles. Everyone does the same calculation with the same chain data, so they all get the same result at the same link in the chain.

Only later, in an [e-mail exchange with Mike Hearn](https://www.bitcoin.com/satoshi-archive/emails/mike-hearn/9/#selection-25.3372-25.4009), did Satoshi hint at his reasoning, to describe what we now call orphan races and selfish mining:

>>Another is the 10 minute block target. I understand this was chosen to
>>allow transactions to propagate through the network. However existing
>>large P2P networks like BGP can propagate new data worldwide in <1
>>minute.
>
>If propagation is 1 minute, then 10 minutes was a good guess.  Then nodes are only losing 10% of their work (1 minute/10 minutes).  If the CPU time wasted by latency was a more significant share, there may be weaknesses I haven't thought of.  An attacker would not be affected by latency, since he's chaining his own blocks, so he would have an advantage.  The chain would temporarily fork more often due to latency.

Since then, technology has progressed immensely and a thriving altcoin industry has emerged, with competitors near-universally preferring shorter block times and demonstrating their viability.
Bitcoin Cash can now follow suit, leveraging modern technology to rethink that 10-minute legacy.

This proposal leans on the same reasoning as Satoshi and uses a more conservative orphan rate threshold (2%) to show that Bitcoin Cash can safely upgrade to a 1-minute target block time and reap a 10x improvement in confirmation speed.

## Why Confirmation Time Matters Even With 0-Conf

With 0-conf transactions, the BCH user experience (UX) is instantaneous, so why does confirmation time even matter?
There are many situations where 0-conf transactions won't be accepted, such as:

- **Risky transactions.** Not all 0-conf transactions are made equal. Transactions with non-P2PKH inputs or those for which a double-spend proof (DSP) has been emitted carry a greater risk of being reversed. Even an otherwise safe P2PKH payment can be downgraded if it spends from an unconfirmed DeFi transaction (non-P2PKH ancestor): the parent's risk cascades, dropping the DSP score to zero. In all these cases the receiver must fall back to 1-conf even if they normally accept 0-conf (e.g., [Bitgree](https://read.cash/@bitgree/bitgree-now-uses-bitcoin-cash-double-spend-proofs-b0f864ec)).
The fallback is not a rare corner; it is the designed response to the first risk signal. Bitgree, a BCH merchant that accepts 0-conf by default, documents it explicitly: "If a double-spend attempt appears during the 4-second waiting period, Bitgree simply displays the 1 confirmation required message, just as it did before. The same applies if double-spend proofs are not applicable to a specific transaction due to technical criteria."
- **Mempool desync.** With public-access covenants (DeFi), many users may be trying to interact with the same contract at nearly the same time.
These contracts normally depend on 0-conf chains for a near-instantaneous user experience.
When an [accidental mempool desync](https://t.me/cauldronDEX/1440) occurs, further user actions are blocked until the next block is mined and contract state resynced: instantly converting fast 0-conf UX into a 1-conf wait.
The race can be avoided with alternative dapp architectures, each with its own trade-offs; see [DeFi UTXO Contention](#defi-utxo-contention).
- **Irreversible transactions.** Examples are cross-chain swaps such as [THORSwap](https://dev.thorchain.org/concepts/delays.html#swapper-clout-reduces-delay), [SideShift](https://docs.sideshift.ai/faq/), and [BasicSwap DEX](https://docs.basicswapdex.com/docs/about/under-the-hood).
These are most sensitive to reversals because the other side of the trade will be irreversible.
- **Multi-coin payment gateways.** Payment providers like [BitPay](https://support.3dcart.com/Knowledgebase/Article/View/1048/2/bitpay-faq-guide-for-merchants#trx-unconfirmed) (merchant network of 130k businesses globally) and [MoonPay](https://dev.moonpay.com/widget/off-ramp-faq#how-many-block-confirmations-does-moonpay-require-before-processing/confirming-receipt-of-my-crypto-off-ramp) (35M verified accounts) won't complete checkout until at least 1-conf.
- **Multi-coin wallets and services.** These simply refuse to implement real-time mempool monitoring, because they simultaneously support hundreds of networks and it would be impractical for them to monitor all mempools.
Instead, their backend will poll all blockchains on regular intervals and update user interfaces only when a transaction gets at least 1 confirmation.
For example, Trust Wallet (50M downloads on Android) won't show a receiving transaction until it has 1 confirmation, and Binance (100M downloads on Android) won't show a pending deposit until it has 2 confirmations.

Even the most advanced 0-conf hardening tools leave the same gap.
Double-spend proofs (DSPs) detect an attack but do not prevent it, while zero-confirmation forfeits (ZCF) and zero-confirmation escrows (ZCE) deter reversal by having the payer post locked collateral that is slashed only if they sign two conflicting versions of the same spend — a highly localized proof-of-stake (see [Evaluation of Alternatives: Zero-confirmation Transactions](./readme.md#zero-confirmation-transactions)).
All three mechanisms require all-P2PKH inputs, so none covers a payment funded by a DeFi or smart-contract transaction: exactly the cases that already fall back to 1-conf today.

Everyone wants to be a 0-conf user, but, once a payment has been made, the decision rests entirely with the receiver.
Even at places that usually accept 0-conf, a single risk signal or a mempool desync event can downgrade the user to a 1-conf wait without warning: suddenly the user is stuck with a 10-minute wait.
Because these scenarios force a fallback to on-chain confirmations, the 10-minute block time becomes the user-visible speed limit.
With 10-minute block time, the 1-conf UX is already slow enough to frustrate users when their user experience is downgraded from 0-conf to 1-conf.

To make matters worse, individual block wait times vary due to the random nature of proof-of-work (PoW) mining.
Even with steady hashpower, about one in four transactions waits over 14 minutes, and one in seven waits over 20 minutes ([Poisson distribution](https://en.wikipedia.org/wiki/Poisson_distribution)), further aggravating the user who is expecting a 10-minute wait.

Real-world wait tolerance supports this: a 2014 American Express survey pegs 13 minutes as the maximum acceptable wait, while a 2017 Arise study says two-thirds of customers want two minutes or less ([source](https://www.icmi.com/resources/2017/what-do-customers-really-think-about-long-wait-times)).
These studies are from 2014 and 2017: as digital payment latency fell, consumer patience fell with it, so the figures above likely overstate users' wait tolerance.

## Confirmation Speed and Variance

In the analyses below, 1-confirmation comparisons assume services that previously required 1 confirmation continue to require 1 confirmation after the change to a 1-minute target, on the basis that they needed the smallest nonzero amount of PoW rather than specifically 10 minutes' worth.
Multi-confirmation comparisons take the worst-case assumption where services increase their confirmation requirements 10x.

Even that worst-case reading still carries a benefit: a service that scales its confirmation requirement 10x gets greater economic resistance for the same wait, the same wall-clock target completes with a fraction of the variance, and progress updates arrive ten times more often, so user-visible stalls and uncertainty shrink even though the expected wait is unchanged.

Faster blocks are best understood as a sliding scale rather than a single trade-off: they are sometimes a benefit to speed, sometimes a benefit to security, and essentially never a downgrade on either.
A service may choose the same wall-clock confirmation policy and get greater economic resistance with less variance, or a finer-grained policy across transaction sizes, or keep the same count and accept that narrower window deliberately — in none of these cases is the network worse off at the service's chosen point than it is today.

### 1-Conf Variance

Variance is baked into PoW, but cutting the target to 1 minute scales the extremes proportionally: every 7th transaction waiting over 20 minutes becomes every 7th over 2 minutes.
Services like payment processors and multi-coin wallets often require one confirmation, yet with 10-minute blocks, 37% of waits exceed 10 minutes and 27% surpass 13 minutes, beyond most users' tolerance.
The tail is where the pain lives: one wait in ten runs past 23 minutes, and one in a hundred past 45.
A 1-minute target flips this: less than 0.1% of waits exceed 7 minutes, half are over in under 42 seconds, and 95% fall within 3 minutes, keeping even the rarest outliers tolerable and delivering an immediate UX upgrade without needing external cooperation.
Compare this to Litecoin's 2.5-minute blocks, where wait times still exceed 3 minutes 30% of the time: BCH leaps ahead, offering a snappier experience than a key competitor.
As users and merchants get used to faster confirmations, it could reinforce 0-conf adoption as a byproduct.

**Table: Probabilities of a 1-conf Transaction Confirming Before Given Time**
<div align="center"><img src="img/1conf-wait-p_by_time.png"></div>

**Table: Updated Likelihood of 1-Conf Wait Time Exceeding Listed Durations**
<div align="center"><img src="img/1conf-wait.png" width="640"></div>

Take a practical example: a user swaps tokens on a BCH DeFi app for 1,000 USD in BCH, then wants to buy a laptop from an online store requiring 1-conf.
Today, there is a 25% chance they get "lucky" and wait 14+ minutes for that confirmation, long enough to get annoyed and complain on social media.
With 1-minute blocks, wait times under 3 minutes become the norm, fast enough to keep the transaction seamless.
This fluidity between DeFi and cash not only retains users but also attracts merchants, who see BCH as both quick and reliable.

Main beneficiaries:

- Cash Users: Individuals paying for goods and services outside the BCH 0-conf ecosystem (e.g., via BitPay or Coinbase Commerce) enjoy faster transaction clearance.
- DeFi Users: Those transitioning from 0-conf DeFi trades to cash payments face reduced delays, smoothing cross-ecosystem interactions.
- New Users: First-time BCH buyers using services requiring 1-conf (e.g., multi-coin wallets or exchanges) experience a quicker, more positive onboarding.
- Reluctant Merchants: Small businesses or online stores hesitant about 0-conf can adopt BCH with faster 1-conf payments, boosting acceptance.
- Advocates: Educators and promoters gain a compelling narrative ("faster than Litecoin"), simplifying outreach to newcomers.

### Multi-conf Variance

Variance affects multi-confirmation cases, too, albeit to a lesser extent:

- A 6-conf target of 60 minutes stretches past 80 minutes about 1 in 5 times, slowing high-value transfers.
- At the same one-in-ten likelihood of a long wait, a 60-minute target stretches past 90 minutes today but only past 70 with sixty 1-minute confirmations — and a wait past 90 minutes falls from about one in ten to under one in a thousand.
- Progress stalls due to 1-conf variance, leaving users guessing; this is especially problematic with services that do not recognize transfers as pending until the first confirmation arrives (e.g. Trust Wallet and Binance).

A 1-minute target fixes this as well: a 60-conf wait aligns closer to 60 minutes, with just a 0.86% chance of exceeding 80 minutes, providing frequent progress updates and making multi-conf more reliable and predictable.

**Table: Probabilities of a Multi-conf Target Transaction Wait Time Completing Before Given Time (Target Wait = 60 minutes)**
<div align="center"><img src="img/Nconf-wait-p_by_time.png"></div>

**Table: Updated Likelihood of 1-Hour Target Wait Time Exceeding Listed Durations**
<div align="center"><img src="img/Nconf-wait.png" width="640"></div>

Likewise, we can analyze a 10-minute target wait (i.e., the familiar 1-conf case discussed earlier):

**Table: Probabilities of a Multi-conf Target Transaction Wait Time Completing Before Given Time (Target Wait = 10 minutes)**
<div align="center"><img src="img/Nconf-wait-p_by_time_10.png"></div>

We can observe that a 10-minute 1-conf has about a 1 in 7 chance of exceeding 20 minutes, while a 1-minute 10-conf has only about a 1 in 200 chance of exceeding 20 minutes.

Main beneficiaries:

- Exchange Users: Individuals moving funds to or between exchanges see more predictable wait times for multi-confirmation transfers.
- Cross-Chain Traders: Users performing atomic swaps or high-value cross-chain transfers benefit from faster, more reliable confirmation windows.
- Arbitrage Traders: Those capitalizing on price differences gain efficiency, enhancing liquidity for the broader BCH ecosystem.
- High-Value Buyers: Customers purchasing big-ticket items (e.g., electronics, real estate) with BCH enjoy quicker transaction finality.
- Payment Gateways: Services batching customer transactions into single withdrawals can process them more consistently within set timeframes.

### Perceived Blockchain Slowness

Beyond actual waits, the blockchain's pace feels slow because longer intervals dominate the timeline.
When a user opens a block explorer, there is a 50% chance the current interval exceeds 17 minutes ([Erlang distribution](https://en.wikipedia.org/wiki/Erlang_distribution)), a phenomenon known as [the hitchhiker's paradox](https://r6.ca/blog/20180225T160548Z.html).
The figure below illustrates this.

**Figure 1: Example Random Durations with 10-Minute Average**
<div align="center"><img src="img/fig1.png"></div>

In this example, the average is 10 minutes (70 minutes total over 7 block intervals), with five short intervals, yet 46 of the 70 minutes belong to longer ones.
Users starting transactions are more likely to hit the longer ones, spawning sayings like "A watched block never confirms."

A 1-minute target softens this: when opening a block explorer, 50% of current intervals exceed 1.7 minutes, still feeling short to most.

### Block Interval Game

To better illustrate just how much variance there is, we have created a game ([play](https://fablous-18ff29.gitlab.io/?d=2025-12-09), [source](https://gitlab.com/0353F40E/fablous/-/blob/master/extras/game/index.html)) that loads 24 hours of real Bitcoin Cash block intervals and lets players pick a random point on the timeline to simulate making a transaction.

**Figure: Block Interval Game**
<div align="center"><img src="img/game1.png" width="50%"></div>

Alternatively, the game can generate 24h of random intervals for a chosen target block time so users can experience how it would play out with the proposed 1-minute target time ([play](https://fablous-18ff29.gitlab.io/?t=60)).

## Zero-Confirmation Transactions and DeFi

### The 0-Conf Adoption Challenge

Zero-confirmation (0-conf) cash transactions shine within their ecosystem, offering fast payments for goods and services.
However, interactions with multi-coin services (e.g., BitPay, Coinbase) introduce delays when confirmations are required.
Adoption strategies have included:

- **Convincing Major Players**: These services often prioritize larger coins, making it tough for BCH's 0-conf advantages to break through the noise.
- **Growing the 0-Conf Ecosystem**: Progress is steady but limited by developer bandwidth and competition from other chains.

New users often onboard via established services, where confirmation delays can sour their first BCH experience.
Reducing block times to 1 minute offers a practical workaround: it slashes 1-conf waits to within user tolerance (e.g., 95% confirm under 3 minutes), making BCH instantly more competitive without requiring widespread 0-conf buy-in upfront.
As faster confirmations draw in users and merchants, the expanded ecosystem could naturally tip the scales toward 0-conf acceptance: more players mean more opportunities for instant payments.
This CHIP doesn't abandon 0-conf advocacy; instead, it strengthens it by easing the on-ramping friction that holds adoption back.

Similarly, 0-conf DeFi transactions excel within their ecosystem, enabling seamless on-chain trades and smart contract interactions.
Yet, transitioning from DeFi to cash payments introduces friction, as DeFi 0-conf transactions cannot leverage double-spend proofs (DSPs), zero-confirmation forfeits (ZCFs), or zero-confirmation escrows (ZCEs): all three mechanisms require all-P2PKH inputs, which a DeFi transaction's covenant or smart-contract ancestry breaks ([Evaluation of Alternatives: Zero-confirmation Transactions](./readme.md#zero-confirmation-transactions)).
Users looking to spend DeFi proceeds face a 1-conf delay, currently 14+ minutes on every 4th transaction, or merchants accepting 0-conf take on added risk.
A 1-minute target block time cuts this wait to 1.4 minutes, narrowing the gap between DeFi's speed and cash's practicality, allowing a smoother transition between the two worlds.

**DSP Notes**

If there is a non-P2PKH ancestor, the DSP score will be 0.

The [DSP specification](https://upgradespecs.bitcoincashnode.org/dsproof/) is explicit about coverage:

>
> If the transaction does not fit any of the following criteria, do not rely on double-spend-proof, and instead either wait for confirmation or apply more stringent risk management:
>
> The transaction must contain all P2PKH.
>
> The transaction must either be spending only from confirmed UTXOs, or all of its ancestors in mempool must also be all-P2PKH transactions (Optional, requires BIP62).
>
> All of the inputs in the relevant transaction, and its mempool ancestor chain (Optional, requires BIP62), must be signed SIGHASH_ALL without ANYONECANPAY.

And the [`getdsproofscore`](https://docs.bitcoincashnode.org/doc/json-rpc/getdsproofscore/) RPC will return 0 in non-covered cases:

>```
>A value of 0.0 indicates that the tx in question or one of its
>mempool ancestors has a dsproof, or that it or one of its mempool
>ancestors does not support dsproofs (not P2PKH), so confidence in
>this tx should be low.
>```

#### 0-Conf Risk Accumulation

A 0-conf payment stays reversible between broadcast and its first confirmation.
While an immediate public double-spend against a DSP-protected payment is caught within seconds regardless of block time, other failure modes depend directly on how long the transaction lingers unconfirmed:

- **Delayed deliberate double-spend.** A conflict broadcast after the merchant has already released goods (or mined privately later) succeeds only if the honest payment is still unconfirmed when the conflict lands — a probability that decays exponentially with the wait.
- **Mempool eviction and desync.** With the current 10-minute block target, transactions can linger in the mempool for 14 minutes or more in 25% of cases — and occasionally 40 minutes — raising the risk of disruptions from unpredictable [mempool evictions](https://documentation.cash/protocol/blockchain/memory-pool.html#removal-of-transactions-from-the-mempool) or accidental mempool desyncs, with no attacker involved.
- **Unconfirmed parent invalidation (where non-DSP 0-conf is accepted).** For recipients who accept 0-conf without filtering out non-P2PKH ancestry, an unconfirmed parent can be orphaned by a competing spend of a shared contract UTXO; because competing spends arrive over time, faster confirmation shrinks the chance of collision proportionally.

A 1-minute block target closes this exposure window ten times sooner in expectation, tail included, with 95% of transactions confirming in under 3 minutes and the occasional 40-minute outlier dropping to a few minutes.
This complements, rather than replaces, detection tools: double-spend proofs flag an attempt but do not prevent it (see [Evaluation of Alternatives: Zero-confirmation Transactions](./readme.md#zero-confirmation-transactions)).

#### DeFi-to-Commerce Transition Friction

A specific pain point emerges when users move from DeFi 0-conf to commerce 0-conf transactions.
Consider a user completing a DeFi trade with P2SH outputs, building a chain of unconfirmed transactions.
They then attempt to pay a merchant with a P2PKH output using those proceeds, after a typical 1-minute delay to navigate the merchant's checkout process.
With 10-minute blocks, there is only a 10% chance the DeFi chain confirms within that minute, leaving the P2PKH transaction with unconfirmed P2SH ancestors.
This drops its double-spend proof (DSP) score to 0, prompting the merchant to demand 1 confirmation, resulting in a 14-minute wait in 25% of cases.
With 1-minute blocks, the chance of confirmation during that 1-minute gap rises to 63%, often allowing the DeFi chain to confirm and the merchant to accept the 0-conf payment instantly with a DSP score of 1.0.
Even if confirmation is missed, the 1-conf wait reliably drops to under 3 minutes (95% of the time), bridging the DeFi-commerce gap seamlessly.

In some cases, wallets may combine a DeFi interaction and merchant payment into a single transaction, such as converting to another asset on the fly while paying.
This combined transaction cannot leverage DSPs, ZCFs, or ZCEs due to its DeFi component.
A risk-averse merchant would then demand 1 confirmation, delaying the process.
With 10-minute blocks, this means cases of 20+ minute waits, while 1-minute blocks reduce it to under 3 minutes.
Faster confirmations thus enhance the user experience for these hybrid DeFi-commerce transactions.

Recent on-chain data shows an increasing trend of single-pub-key (SPK) outputs being created from non-single-pub-key (nonSPK) inputs.
With increasing DeFi adoption, we expect this trend to continue.

**Figure: BCH Outputs by Type and Immediate Ancestry Type**
<div align="center"><img src="img/outs-ancestry.png" width="50%"></div>

#### Potential 0-Conf Adoption Benefits

By reducing block times to 1 minute, BCH becomes more appealing to new users and services that currently shy away from 0-conf due to first confirmation delays.
A larger, more active user base creates a virtuous cycle: more merchants adopt BCH, increasing opportunities for instant 0-conf transactions.
Additionally, faster confirmations lower the perceived risk of accepting 0-conf payments, as merchants can fall back to 1-conf with minimal delay if needed.
This bridges the gap between 0-conf speed and confirmation security, making BCH an everyday cash and DeFi powerhouse.

Main beneficiaries:

- Hesitant Merchants: Businesses wary of 0-conf risks can rely on fast 1-conf as a fallback, gradually building trust in instant payments.
- DeFi Users: Participants in 0-conf DeFi transactions face fewer disruptions from UTXO contention and miner extractable value (MEV), thanks to faster block resolutions.
- App Developers: Creators of wallets and payment apps can more convincingly promote BCH as both fast and secure, appealing to a wider audience.
- Casual Users: Everyday spenders (e.g., buying coffee) benefit from an expanding 0-conf ecosystem as merchant adoption grows.

### DeFi UTXO Contention

DeFi functions well with 0-conf, where user actions create long unconfirmed chains of transactions.
Due to the asynchronous nature of user actions and the public mempool, two users may attempt to act on the same UTXO simultaneously.
Until a block is mined, neither user knows for certain which transaction will be rejected.
From one user's perspective, their entire chain of actions could be rolled back once a block confirms — often preventing immediate replay in the next block if another user has spent a dependency UTXO.
This risk grows as DeFi adoption on BCH increases, threatening reliability for an expanding user base.
Beyond the DeFi-to-cash friction noted earlier, block times also affect DeFi's internal consistency.
Reducing block times from 10 minutes to 1 minute wouldn't eliminate mempool contention, but it would cut the common recovery wait to under 3 minutes, enabling faster retries and improving user experience for all participants.

Architectural choices can also avoid the race, each with its own trade-off.
A dapp can serialize its own broadcasts — building and sending each spend of the contract's UTXO in strict order, so only one is ever in flight — but unless the contract itself admits only one valid next spender per state, this is a policy rather than an enforcement mechanism.
With such a contract, a rival spend is invalid by script and never enters the race, and the trade-off becomes liveness: progress stalls if the authorized spender stops acting.
A contract can also sidestep ordering entirely — a matching design that fills every order regardless of arrangement — but that retains the miner as the arranger (see [Miner Extractable Value (MEV)](#miner-extractable-value-mev)), and it still does not restore safe 0-conf spending: the trader's resulting balance output depends on the chosen arrangement, so a 0-conf spend built against the forecast transaction can see its parent orphaned.
Whichever design is chosen, a block is still what finally pins down whose state and which output survive, which is why faster blocks shorten the wait for everyone.

### Miner Extractable Value (MEV)

Smart contract UTXOs, depending on their design, may allow miners to reorder 0-conf transactions for profit — a phenomenon known as Miner Extractable Value (MEV).
For example, miners could rearrange blind buy or sell offers to maximize their own gains, e.g. by pairing orders to widen the spread.
If a chain of such transactions is reordered, it could break dependent transactions.
Reducing block times from 10 minutes to 1 minute wouldn't eliminate this problem, but it would shorten the average recovery wait to just a few minutes, allowing users to retry faster.

Additionally, shorter block intervals could reduce the incentive for MEV extraction.
With less time between blocks, fewer transactions accumulate in the mempool, limiting opportunities for miners to manipulate ordering profitably.
Consider a 40-minute outlier interval under the current system: the mempool could fill with MEV-rich transactions, and when a block finally confirms, many frustrated users might discover, after a long wait, that their transactions failed.
With 1-minute blocks, users would learn of failures sooner, and the lower accumulation of transactions per interval would decrease the likelihood of such disruptions.
This enhances DeFi reliability and user trust, supporting broader adoption.

## Further Benefits

### Reduced Reliance on Centralized Exchanges

Beyond the user-experience improvements at CEX-affiliated payment gateways noted above, faster confirmations also strengthen self-custody as a practical alternative to leaving funds on CEXes.
Faster confirmations are sometimes mischaracterized as a concession to centralized exchanges (CEXes) and their confirmation requirements.
The opposite is true: this upgrade reduces BCH users' need for CEXes by making self-custody and DeFi a more practical alternative.

Why do users keep funds on CEXes in the first place?
Largely because they want to trade, and current confirmation times make it impractical to deposit, trade, and withdraw on every transaction.
Holding funds on a CEX is the path of least resistance, with the trade-off being loss of self-custody, exposure to platform risk, and dependence on third-party policies.

Faster confirmations weaken that trade-off in three complementary ways:

- **On-chain DEXes run smoother.**
Cauldron, Fex.cash, BCH Bull, and similar venues benefit from faster UTXO contention recovery (see [DeFi UTXO Contention](#defi-utxo-contention)) and lower DeFi-to-cash transition friction (see [DeFi-to-Commerce Transition Friction](#defi-to-commerce-transition-friction)).
A user trading on-chain experiences less variance, fewer stuck states, and faster recovery from mempool contention.
- **Cross-chain DEXes become more responsive.**
Protocols like THORSwap perform non-custodial cross-chain swaps but still require a number of source-chain confirmations before releasing destination-chain funds.
Reducing 1-conf wait from "14 minutes 25% of the time" to "under 3 minutes 95% of the time" cuts directly into the user-visible delay of every such swap, making BCH a more attractive leg of cross-chain trades.
- **Lightweight swap services become friendlier to BCH.**
Services like SideShift, FixedFloat, and similar instant-swap venues already accept 0-conf or 1-conf for small amounts, but their thresholds for skipping confirmations are tuned to each chain's expected confirmation time.
Faster BCH confirmations raise the amount range at which such services can safely accept BCH without waiting for more confirmations, smoothing the experience for users moving in and out of BCH for routine swap activity.

The cumulative effect is that users have less reason to leave funds parked on CEXes between trades, and CEXes themselves face stronger competition from non-custodial and minimally-custodial alternatives.
This is a structural improvement to BCH's self-custody story, not a concession to centralized intermediaries.
The CEX UX improvement (faster deposits and withdrawals when users do interact with them) is a side benefit, not the goal.

Main beneficiaries:

- Self-Custody Users: Those who currently park funds on CEXes for trading convenience gain a more viable DeFi alternative.
- DEX Operators: On-chain trading venues see smoother operation, attracting more volume.
- Cross-Chain Traders: Users of protocols like THORSwap experience less swap-completion delay on BCH legs.
- Swap Service Users: Those using SideShift-style instant swap venues benefit from higher 0-conf and 1-conf thresholds.
- Privacy-Conscious Users: Reduced reliance on KYC-gated CEXes for routine trading activity.

### Blockchain Time Granularity

A receiver can only ask for whole confirmations, so the block interval is the step size of every speed-versus-security choice: today the only available unit is the 10-minute block — 10 minutes, 20, 30, and nothing in between, with no way to specify a 2-minute or 5-minute confirmation target.
At a 1-minute target the same choice becomes a 1-minute dial: a service can price a small payment at 2–3 confirmations and a large one at 60, instead of rounding both to the same coarse grid.

BCH's "clock" only ticks when a block is mined, meaning clock precision is also tied to target block time.
Shortening the target block time helps smart contract locktimes in two distinct ways: time-mode (MTP-based) locks gain 10x finer granularity because median-time-past advances in ~1-minute steps instead of ~10-minute ones, while height-mode locks keep their normalized 10-minute units and gain lower timeout variance — for example, a 1-hour lock shifts from 6 ten-minute blocks (10% chance of exceeding 93 minutes) to 60 one-minute blocks (10% chance of exceeding 70 minutes), making timeouts more predictable.

A 1-minute block clock also matches the cadence BCH DeFi already runs on off-chain: the oracle services underpinning it (General Protocols' oracles, Moria, and Paryon) all publish time signals at 1-minute intervals by independent design choices.
They could run faster or slower, but converged on 1 minute as a practical trade-off.
Aligning the chain's clock with these feeds means MTP advances on the same 1-minute cadence as the oracle time feeds contracts already consume, making chain-native time a more practical alternative for contracts that would otherwise reach for an external oracle.

Similarly, block reward payouts occur more often; small pools see payout gaps shrink from hours to minutes, leveling the field with larger players and making smaller pools more viable.

Main beneficiaries:

- Smart Contract Developers: Able to use time-mode locks with 10x finer granularity as median-time-past advances in smaller steps, while height-mode locks gain tighter timeout variance without changing units.
- DeFi Users: Contracts that use locktimes behave more responsively and predictably.
- Miners: Smaller mining pools experience less reward variance over time, improving operational predictability.

### More Responsive Mempool Fee Decay

When mempool overflows, the lowest fee rate transactions are evicted and the minimum relay fee is temporarily raised.
This fee decays back to the floor value over time, but the decay algorithm only advances after a block is mined.
With 10-minute blocks, a 40-minute outlier block (which occurs ~2% of the time) can delay fee decay by 40 minutes.
With 1-minute blocks, such delays are capped at the occasional slow block of a few minutes, making fee recovery more consistent.

Main beneficiaries:

- Users: After a burst of activity, the minimum relay fee returns to normal more predictably.
- Merchants: More consistent fee behavior reduces uncertainty when estimating transaction costs.

### Smaller Reorg Disruptions

Orphan races become modestly more frequent at a 1-minute target, but each one involves a block holding roughly one tenth the transactions.
With mempools typically synced, both competing blocks contain nearly the same transactions, so most payments keep their confirmation through the race — re-confirmed at the same height under a different block hash — and only the losing block's exclusive transactions return to the mempool.
That exclusive set scales with block size, so the disruption profile shifts from rare large rollbacks to small, quickly re-confirmed ones, for users and for the reorg-handling code paths of wallets, indexers and explorers alike.

### Improved Difficulty Adjustment Stability

Faster blocks improve the difficulty adjustment algorithm's behavior in two ways.

**Reduced volatility from natural variance.**

Block production follows a Poisson process with high per-block variance.
With 10-minute target, a single 40-minute block puts the network 30 minutes behind schedule, triggering a 0.72% difficulty reduction.
Such deviations are common: roughly 5% of blocks take longer than 3x the target time.
With 1-minute target, the same 30-minute lag requires an unlikely streak of 30 consecutive slow blocks.
Individual blocks still vary, but deviations partially cancel out over the same wall-clock period.
This reduces unnecessary difficulty oscillations caused by random fluctuations rather than actual hashrate changes.

**More graceful degradation during hashrate drops.**

When hashrate falls, blocks slow proportionally.
At 10% of normal hashrate, 10-minute target blocks arrive every ~100 minutes, rendering the network nearly unusable.
With 1-minute target, the same hashrate produces ~10-minute blocks: degraded but functional.
Recovery is also easier on the miners, as the lower absolute difficulty means fewer hashes are needed to produce the blocks that bring the network back to normal cadence.

These properties make Bitcoin Cash more robust against hashrate volatility, whether from competition with other SHA256d chains or from market downturns that reduce mining profitability across the industry.

**Improved perceived liveness.**

Users checking block explorers will consistently find recent blocks.
With 10-minute target, gaps of 30+ minutes are routine and can cause uncertainty about network health.
With 1-minute target, such gaps become rare, providing continuous visible evidence that the network is operating normally.
During periods of market volatility and heightened attention, this consistent block production reinforces confidence in network stability.

### Reduced Memory Requirements

Typically, nodes and other software will keep the whole block in memory while processing it or serving it.
The current block size limit of 32 MB seems negligible compared to the amount of RAM typically available in today's devices.
However, nodes may want to serve clients requesting whole blocks as JSON, which amplifies the memory footprint 3-4x.
Then, if multiple clients simultaneously request different blocks, the RAM requirement grows with the number of simultaneous requests.

With a reduced target block time of 1 minute, the current maximum block size limit is reduced to 3.2 MB, making it easier to concurrently serve a greater number of clients with the same available RAM.

### Narrower Quantum On-Spend Window

Cryptographically relevant quantum computers (CRQCs) threaten elliptic-curve signatures (`secp256k1`) through Shor's algorithm, though Proof-of-Work and cryptographic hashes remain resilient.
For standard BCH outputs whose public keys are hidden behind a hash (P2PKH and non-reused P2SH), an attacker cannot derive the private key while coins sit at rest.
The key is revealed only when the owner broadcasts a spending transaction, creating a race — an "on-spend" attack — to recover the private key and get a conflicting transaction mined before the legitimate spend confirms.

In [*Securing Elliptic Curve Cryptocurrencies against Quantum Vulnerabilities: Resource Estimates and Mitigations*](https://quantumai.google/static/site-assets/downloads/cryptocurrency-whitepaper.pdf) (March 2026), Babbush et al. (Google Quantum AI) show that 256-bit `secp256k1` ECDLP can be solved with ≤1,200 logical qubits and ≤90 million Toffoli gates (or ≤1,450 logical qubits and ≤70 million Toffoli gates), executing on fewer than half a million physical qubits on a fast-clock superconducting architecture.
From scratch, those circuits take an estimated 18–23 minutes; because the first half of the computation depends only on public protocol parameters, a machine kept in a "primed" state cuts the in-flight recovery time to roughly **9–12 minutes** once a public key appears in the mempool.
The authors specifically highlight that this brings on-spend attacks within the 10-minute average block interval of Bitcoin and Bitcoin Cash:

- **With 10-minute blocks**, roughly 41% of blocks take longer than 9 minutes, 25% exceed 14 minutes, and ~10% exceed 23 minutes — putting even un-parallelized, first-generation fast-clock CRQCs comfortably inside ordinary confirmation intervals.
- **With 1-minute blocks**, 95% of transactions confirm in under 3 minutes, fewer than 0.1% exceed 7 minutes, and roughly 1 in 8,000 exceeds 9 minutes. A single first-generation fast-clock CRQC can no longer keep pace with normal block confirmation, forcing an attacker to either parallelize across many primed machines (the paper notes 11 primed machines yield a ~6.5x speedup, still ~1.4 minutes) or combine the attack with hashpower to delay confirmation.

Faster blocks are **not** a substitute for migrating to Post-Quantum Cryptography (PQC).
They do not protect keys already exposed at rest (such as P2PK outputs or reused addresses), and later-generation or heavily parallelized CRQCs could eventually close even a 1-minute window.
Rather, shrinking the in-flight exposure window by 10x serves as a practical defense-in-depth measure that widens the safety margin against early CRQCs while PQC solutions are designed, standardized, and deployed.
