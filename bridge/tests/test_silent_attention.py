import asyncio
import json
import threading

from pet_bridge import attention, gateway_server as server
from . import test_gateway_flow as flow, test_gateway_conversation as conversation
from . import test_gateway_core as media
from . import test_gateway_server as http


class SilentDelivery(flow.FlowCase):
    async def asyncSetUp(self):
        await super().asyncSetUp()
        self.cfg=http.make_cfg(self.base,state_root=str(self.base))
        self.gw=server._Gateway(self.cfg, server.Secret("unused"),
            server.AuthRegistry(), self.runner, self.ops, server.ServeDeps())
        self.target=attention.scope(self.binding.binding_id,self.binding.session_id)

    async def get(self, **kw):
        response=await self.gw.handle(http.request_for(path=attention.ROUTE, **kw))
        if not kw or kw.get("headers"):
            self.assertEqual(response.status,200,response.body)
        return response

    async def test_exact_reply_after_media_closes_and_gateway_question_while_muted(self):
        self.client.reply_pending=True
        self.client.echo_sent_text=True
        self.client.reply_text=conversation.REPLY_TEXT
        fs=self.new_session()
        fs.go()
        await fs.feed(flow.ASSISTANT_START)
        await fs.feed(conversation.BEGIN)
        await fs.push(media.delta("e1","request 1",1000,1500))
        await fs.push(media.delegation("d1"))
        await self.clock.advance(1.5)
        command=self.client.last_command
        self.assertEqual(self.record(command)["state"],"ACCEPTED")
        await self.clock.advance(90)
        await fs.feed('{"type":"session.close"}')
        await fs.finish()
        self.assertEqual(len(self.client.posts),1)
        self.assertEqual(self.gw.sessions_started,0)
        self.assertIsNone(json.loads((await self.get()).body)["message"])
        await self.clock.advance(120)
        self.client.reply_pending=False
        reply=json.loads((await self.get()).body)["message"]
        self.assertEqual((reply["kind"],reply["text"]),("reply",conversation.REPLY_TEXT))
        self.assertEqual(json.loads((await self.get()).body)["message"],reply)
        ack=await self.get(method="POST",headers=[("X-Pocket-Dismiss",reply["receipt"])])
        self.assertIsNone(json.loads(ack.body)["message"])
        self.assertIsNone(json.loads((await self.get()).body)["message"])
        with attention.database(self.base) as db:
            attention.publish(db,self.target,"pick-branch",1,"question","Which branch should I use?")
        question=json.loads((await self.get()).body)["message"]
        self.assertEqual(question["text"],"Which branch should I use?")
        with attention.database(self.base) as db:
            attention.publish(db,self.target,"pick-branch",2,"question","Which release branch?")
            attention.publish(db,self.target,"pick-branch",1,"question","Stale")
        changed=json.loads((await self.get(method="POST",headers=[("X-Pocket-Dismiss",question["receipt"])] )).body)["message"]
        self.assertEqual(changed["text"],"Which release branch?")
        self.assertEqual(len(self.client.posts),1)
        self.assertEqual(self.gw.sessions_started,0)

    async def test_slow_observation_leaves_voice_runner_available(self):
        entered, release = threading.Event(), threading.Event()
        def observe():
            entered.set()
            if not release.wait(4):
                raise AssertionError("voice runner was blocked")
            return object()
        self.ops.prepare_attention=lambda root, dismiss: (None, (self.binding, [], observe))
        self.ops.complete_attention=lambda *args: None
        pending=asyncio.create_task(self.get())
        try:
            self.assertTrue(await asyncio.to_thread(entered.wait, 2))
            self.assertTrue(await asyncio.wait_for(self.runner.run("status",lambda: True),1))
            self.assertEqual((await self.gw.handle(http.request_for(path=attention.ROUTE))).status,409)
        finally:
            release.set()
        self.assertIsNone(json.loads((await pending).body)["message"])

    async def test_rejects_foreign_binding_bad_auth_and_unrelated_ack(self):
        with attention.database(self.base) as db:
            attention.publish(db,"some-other-binding","q1",1,"question","Private question")
        self.assertEqual((await self.get(bearer=None)).status,401)
        self.assertEqual((await self.get(host="another.host")).status,421)
        self.assertEqual((await self.get(method="POST")).status,400)
        self.assertIsNone(json.loads((await self.get()).body)["message"])
        self.assertEqual(self.gw.sessions_started,0)
